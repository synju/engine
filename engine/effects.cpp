#include "engine/effects.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <vector>

#include <Effekseer.h>
#include <EffekseerRendererCommon/EffekseerRenderer.CommonUtils.h>
#include <EffekseerRendererCommon/EffekseerRenderer.ModelRendererBase.h>
#include <EffekseerRendererCommon/EffekseerRenderer.Renderer.h>
#include <EffekseerRendererCommon/EffekseerRenderer.RibbonRendererBase.h>
#include <EffekseerRendererCommon/EffekseerRenderer.RingRendererBase.h>
#include <EffekseerRendererCommon/EffekseerRenderer.SpriteRendererBase.h>
#include <EffekseerRendererCommon/EffekseerRenderer.StandardRenderer.h>
#include <EffekseerRendererCommon/EffekseerRenderer.TrackRendererBase.h>

#include "engine/image.h"

namespace engine {
namespace {

namespace efk = Effekseer;
namespace efr = EffekseerRenderer;
using Sort = efr::StandardRendererState;
using Point = efr::AdvancedLightingVertex;

constexpr std::uint32_t CORNERS[] = {
#include "shaders/effect.vert.inc"
};
constexpr std::uint32_t COLOURS[] = {
#include "shaders/effect.frag.inc"
};

constexpr int MOST = 16384;                       // squares at once in one part of an effect
constexpr int COARSE = 64;
constexpr int EACH = 9, ACROSS = 256;             // numbers of four for a corner, corners in a row: as in effect.vert

/** From the colours of a screen to light. */
float lightOf(float c) { return c < 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }

// Effekseer has y up, we have z.
efk::Vector3D theirs(Vec3 v) { return {v.x, v.z, -v.y}; }
Vec3 ours(float x, float y, float z) { return {x, -z, y}; }

/** A picture of ours, as Effekseer hands it about. */
struct Sheet final : efk::Backend::Texture {
  Sheet(engine::Texture its_, int width, int height) : its(its_) { param_.Size = {width, height, 1}; }
  engine::Texture its;
  std::vector<Vec3> shines;                       // how much light it gives, in COARSE by COARSE parts, from the top; empty: 1 everywhere

  /** The same for a part of it. */
  Vec3 shining(float left, float top, float right, float bottom) const {
    if (shines.empty()) return {1, 1, 1};
    constexpr int LOOKS = 4;
    Vec3 sum{};
    for (int y = 0; y < LOOKS; y++) for (int x = 0; x < LOOKS; x++) {
      const auto cell = [](float from, float to, int k) { const float at = from + (to - from) * (static_cast<float>(k) + 0.5f) / LOOKS; return std::clamp(static_cast<int>((at - std::floor(at)) * COARSE), 0, COARSE - 1); };
      sum += shines[static_cast<std::size_t>(cell(top, bottom, y) * COARSE + cell(left, right, x))];
    }
    return sum * (1.0f / (LOOKS * LOOKS));
  }
};

/** Why an effect can't be used; Effekseer itself does not say. */
using Problem = std::shared_ptr<std::string>;

class Pictures final : public efk::TextureLoader {
public:
  Pictures(Window& window_, Problem problem_) : window(window_), problem(std::move(problem_)) {}
  efk::TextureRef Load(const char16_t* path, efk::TextureType) override {
    std::string name(4 * std::char_traits<char16_t>::length(path) + 1, '\0');
    name.resize(static_cast<std::size_t>(efk::ConvertUtf16ToUtf8(name.data(), static_cast<int32_t>(name.size()), path)));
    try { return laid(readImage(name)); } catch (const std::exception& reason) { *problem = reason.what(); return nullptr; }
  }
  efk::TextureRef Load(const void* data, int32_t size, efk::TextureType, bool) override {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    try { return laid(readImage("A picture in an effect", {bytes, bytes + size}, 0, Keep::Four)); } catch (const std::exception& reason) { *problem = reason.what(); return nullptr; }
  }

private:
  efk::TextureRef laid(const Image& image) {
    const std::size_t row = static_cast<std::size_t>(image.width) * 4;
    std::vector<std::uint8_t> dots(image.dots.size());             // theirs start at the top
    for (std::size_t from = 0; from < dots.size(); from += row) std::copy_n(image.dots.begin() + static_cast<std::ptrdiff_t>(from), row, dots.end() - static_cast<std::ptrdiff_t>(from + row));
    const engine::Texture its = window.texture({.width = image.width, .height = image.height, .dots = Dots::Plain, .levels = 0});
    window.fill(its, dots.data(), dots.size(), 0, 0, true);
    auto made = efk::MakeRefPtr<efk::Texture>();
    auto sheet = efk::MakeRefPtr<Sheet>(its, image.width, image.height);
    sheet->shines.resize(COARSE * COARSE);
    const auto part = [](int k, int all) { return static_cast<std::size_t>(k * COARSE / all); };
    std::vector<float> many(COARSE * COARSE);
    std::array<float, 256> light;
    for (std::size_t k = 0; k < 256; k++) light[k] = lightOf(static_cast<float>(k) / 255);
    for (int y = 0; y < image.height; y++) for (int x = 0; x < image.width; x++) {
      const std::uint8_t* dot = &dots[static_cast<std::size_t>(y) * row + static_cast<std::size_t>(x) * 4];
      const std::size_t k = part(y, image.height) * COARSE + part(x, image.width);
      sheet->shines[k] += Vec3{light[dot[0]], light[dot[1]], light[dot[2]]} * (static_cast<float>(dot[3]) / 255); many[k]++;
    }
    for (std::size_t k = 0; k < many.size(); k++) if (many[k] > 0) sheet->shines[k] = sheet->shines[k] * (1 / many[k]);
    made->SetBackend(sheet);
    return made;
  }
  Window& window;
  Problem problem;
};

/** Only says that there are none. */
class NoCardParticles final : public efk::GpuParticleFactory {
public:
  explicit NoCardParticles(Problem problem_) : problem(std::move(problem_)) {}
  efk::GpuParticles::ResourceRef CreateResource(const efk::GpuParticles::ParamSet&, const efk::Effect*) override { *problem = "it has particles that live on the graphics card"; return nullptr; }
private:
  Problem problem;
};

/** Squares that are drawn the same way, one after the other. */
struct Batch { Sort sort; std::size_t first = 0, many = 0; bool rim = false; efk::FalloffParameter falloff{}; };

/** Gathers the corners of everything there is to draw, in its order. */
class Gather {
public:
  std::vector<Point> points;
  std::vector<Batch> batches;

  Point* room(const Sort& sort, int count, bool alone = false) {
    const std::size_t first = points.size();
    points.resize(first + static_cast<std::size_t>(count));
    if (alone || !alike || batches.empty() || !(batches.back().sort == sort)) { batches.push_back({sort, first, 0}); alike = !alone; }
    batches.back().many += static_cast<std::size_t>(count);
    return points.data() + first;
  }

  // What Effekseer's own parts call.
  void BeginRenderingAndRenderingIfRequired(Sort sort, int32_t count, int& stride, void*& data) {
    sort.Collector.ShaderType = efr::RendererShaderType::AdvancedLit;            // the corner that has everything
    stride = sizeof(Point);
    data = room(sort, std::max(count, 0));
    if (count <= 0) data = nullptr;
  }
  void EndRenderingAndRenderingIfRequired() {}
  void ResetAndRenderingIfRequired() {}
  const Sort& GetState() const { return batches.back().sort; }

private:
  bool alike = false;                             // whether more may join the last one
};

class Painter;

class Models final : public efr::ModelRendererBase {
public:
  explicit Models(Painter& painter_) : painter(painter_) {}
  void BeginRendering(const NodeParameter& parameter, int32_t count, void* data) override;
  void Rendering(const NodeParameter& parameter, const InstanceParameter& one, void* data) override;
  void EndRendering(const NodeParameter& parameter, void* data) override;
private:
  Painter& painter;
};

/** What Effekseer takes for its renderer. It draws nothing: it only gathers. */
class Painter final : public efr::Renderer {
public:
  Painter(Window& window_, Problem problem_) : window(window_), problem(std::move(problem_)) { GetImpl()->CreateProxyTextures(this); }
  ~Painter() override { GetImpl()->DeleteProxyTextures(this); }

  Gather gather;
  Gather* GetStandardRenderer() { return &gather; }

  efk::Backend::TextureRef CreateProxyTexture(efr::ProxyTextureType type) override {
    const std::array<std::uint8_t, 4> dot = type == efr::ProxyTextureType::White ? std::array<std::uint8_t, 4>{255, 255, 255, 255} : std::array<std::uint8_t, 4>{128, 128, 255, 255};
    const engine::Texture its = window.texture({.width = 1, .height = 1, .dots = Dots::Plain});
    window.fill(its, dot.data(), dot.size());
    return efk::MakeRefPtr<Sheet>(its, 1, 1);
  }
  int32_t GetSquareMaxCount() const override { return MOST; }
  efk::SpriteRendererRef CreateSpriteRenderer() override { return efk::SpriteRendererRef(new efr::SpriteRendererBase<Painter, false>(this)); }
  efk::RibbonRendererRef CreateRibbonRenderer() override { return efk::RibbonRendererRef(new efr::RibbonRendererBase<Painter, false>(this)); }
  efk::RingRendererRef CreateRingRenderer() override { return efk::RingRendererRef(new efr::RingRendererBase<Painter, false>(this)); }
  efk::TrackRendererRef CreateTrackRenderer() override { return efk::TrackRendererRef(new efr::TrackRendererBase<Painter, false>(this)); }
  efk::ModelRendererRef CreateModelRenderer() override { return efk::ModelRendererRef(new Models(*this)); }
  efk::TextureLoaderRef CreateTextureLoader(efk::FileInterfaceRef = nullptr) override { return efk::MakeRefPtr<Pictures>(window, problem); }
  efk::ModelLoaderRef CreateModelLoader(efk::FileInterfaceRef files = nullptr) override { return efr::CreateModelLoader(nullptr, files); }
  efk::MaterialLoaderRef CreateMaterialLoader(efk::FileInterfaceRef = nullptr) override { return nullptr; }

  int AddRef() override { return ++held; }
  int GetRef() override { return held; }
  int Release() override { const int left = --held; if (!left) delete this; return left; }

  // Of no use here.
  void OnLostDevice() override {}
  void OnResetDevice() override {}
  void SetRestorationOfStatesFlag(bool) override {}
  bool BeginRendering() override { return true; }
  bool EndRendering() override { return true; }
  void ResetRenderState() override {}
  efr::DistortingCallback* GetDistortingCallback() override { return nullptr; }
  void SetDistortingCallback(efr::DistortingCallback* callback) override { delete callback; }

private:
  Window& window;
  Problem problem;
  std::atomic<int> held = 1;
};

void Models::BeginRendering(const NodeParameter& parameter, int32_t count, void* data) { BeginRendering_(&painter, parameter, count, data); }
void Models::Rendering(const NodeParameter& parameter, const InstanceParameter& one, void* data) { Rendering_(&painter, parameter, one, data); }

std::uint8_t byte(float one) { return static_cast<std::uint8_t>(std::clamp(one, 0.0f, 1.0f) * 255 + 0.5f); }
std::uint8_t times(int a, int b) { return static_cast<std::uint8_t>(a * b / 255); }

/** Every triangle becomes a square whose last two corners are one. */
void Models::EndRendering(const NodeParameter& parameter, void* data) {
  if (matrixes_.empty()) return;
  const efk::ModelRef model = parameter.IsExternalMode ? parameter.ExternalModel : parameter.ModelIndex < 0 ? nullptr
    : parameter.IsProceduralMode ? parameter.EffectPointer->GetProceduralModel(parameter.ModelIndex) : parameter.EffectPointer->GetModel(parameter.ModelIndex);
  if (model == nullptr || model->GetFrameCount() <= 0) return;
  SortTemporaryValues(&painter, parameter);

  efk::NodeRendererBasicParameter& basic = *parameter.BasicParameterPtr;
  Sort sort;
  sort.CullingType = parameter.Culling;
  sort.Flipbook = efr::ToState(basic.Flipbook);
  sort.UVDistortionIntensity = basic.UVDistortionIntensity;
  sort.TextureBlendType = basic.TextureBlendType;
  sort.BlendUVDistortionIntensity = basic.BlendUVDistortionIntensity;
  sort.EmissiveScaling = basic.EmissiveScaling;
  sort.EdgeThreshold = basic.EdgeThreshold;
  std::copy_n(basic.EdgeColor, 4, sort.EdgeColor);
  sort.EdgeColorScaling = basic.EdgeColorScaling;
  sort.IsAlphaCuttoffEnabled = basic.IsAlphaCutoffEnabled;
  sort.Maginification = parameter.Magnification;
  sort.Distortion = basic.MaterialType == efk::RendererMaterialType::BackDistortion;
  sort.DistortionIntensity = basic.DistortionIntensity;
  sort.MaterialType = basic.MaterialType;
  sort.HandleUserData = data;
  sort.CopyMaterialFromParameterToState(&painter, parameter.EffectPointer, &basic);

  const efk::Vector3D eye = painter.GetCameraPosition();
  const Vec3 from{eye.X, eye.Y, eye.Z};
  std::vector<Point> all;
  for (std::size_t k = 0; k < matrixes_.size(); k++) {
    efk::SIMD::Mat44f place = matrixes_[k];
    if (parameter.EnableViewOffset) efr::ApplyViewOffset(place, painter.GetCameraMatrix(), viewOffsetDistance_[k]);
    efr::ApplyDepthParameters(place, efr::NormalizeCameraFrontForRenderingSpace(efk::SIMD::Vec3f(painter.GetCameraFrontDirection()), parameter.IsRightHand, parameter.RenderingCoordinateTransform),
      painter.GetCameraPosition(), parameter.DepthParameterPtr, parameter.IsRightHand);
    const efk::Matrix44 m = efk::SIMD::ToStruct(place);
    const auto put = [&m](const efk::Vector3D& v, float w) {
      return Vec3{v.X * m.Values[0][0] + v.Y * m.Values[1][0] + v.Z * m.Values[2][0] + w * m.Values[3][0], v.X * m.Values[0][1] + v.Y * m.Values[1][1] + v.Z * m.Values[2][1] + w * m.Values[3][1],
        v.X * m.Values[0][2] + v.Y * m.Values[1][2] + v.Z * m.Values[2][2] + w * m.Values[3][2]};
    };
    const auto way = [&put](const efk::Vector3D& v) {
      const Vec3 turned = put(v, 0); const float far = length(turned), much = far > 0 ? 0.5f / far : 0;
      return efr::VertexColor(byte(turned.x * much + 0.5f), byte(turned.y * much + 0.5f), byte(turned.z * much + 0.5f), 255);
    };
    const int frame = times_[k] % model->GetFrameCount();
    const efk::Model::Vertex* corners = model->GetVertexes(frame);
    all.resize(static_cast<std::size_t>(model->GetVertexCount(frame)));
    for (std::size_t n = 0; n < all.size(); n++) {
      const efk::Model::Vertex& corner = corners[n];
      Point& one = all[n];
      const Vec3 at = put(corner.Position, 1);
      one.Pos = {at.x, at.y, at.z};
      const efk::Color& tint = colors_[k];
      one.Col = efr::VertexColor(times(tint.R, corner.VColor.R), times(tint.G, corner.VColor.G), times(tint.B, corner.VColor.B), times(tint.A, corner.VColor.A));
      one.Normal = way(corner.Normal); one.Tangent = way(corner.Tangent);
      const auto laid = [&corner](const efk::RectF& part, float* into) { into[0] = part.X + corner.UV1.X * part.Width; into[1] = part.Y + corner.UV1.Y * part.Height; };
      laid(uv_[k], one.UV); laid(alphaUv_[k], one.AlphaUV); laid(uvDistortionUv_[k], one.UVDistortionUV);
      laid(blendUv_[k], one.BlendUV); laid(blendAlphaUv_[k], one.BlendAlphaUV); laid(blendUvDistortionUv_[k], one.BlendUVDistortionUV);
      one.FlipbookIndexAndNextRate = flipbookIndexAndNextRate_[k];
      one.AlphaThreshold = alphaThreshold_[k];
    }
    const int many = model->GetFaceCount(frame);
    if (many <= 0) continue;
    Point* into = painter.gather.room(sort, many * 4, true);      // alone: what colour its rim has is no part of the sort
    painter.gather.batches.back().rim = parameter.EnableFalloff; painter.gather.batches.back().falloff = parameter.FalloffParam;
    for (int n = 0; n < many; n++, into += 4) {
      const auto& three = model->GetFaces(frame)[n].Indexes;
      const Point &a = all[static_cast<std::size_t>(three[0])], &b = all[static_cast<std::size_t>(three[1])], &c = all[static_cast<std::size_t>(three[2])];
      const Vec3 p{a.Pos.X, a.Pos.Y, a.Pos.Z}, q{b.Pos.X, b.Pos.Y, b.Pos.Z}, r{c.Pos.X, c.Pos.Y, c.Pos.Z};
      const float side = dot(cross(q - p, r - p), from - p);       // more than 0: its corners go round against the clock
      const bool shown = parameter.Culling == efk::CullingType::Double || (parameter.Culling == efk::CullingType::Front ? side < 0 : side > 0);
      into[3] = a; into[1] = shown ? b : a; into[0] = into[2] = shown ? c : a;
    }
  }
}

/** Which picture of a strip of them comes after this one, and how far it is towards that. */
std::array<float, 3> after(const efr::RendererStateFlipbook& book, float number, const float* uv) {
  if (!book.EnableInterpolation || book.FlipbookDivideX <= 0) return {uv[0], uv[1], 0};
  const float all = static_cast<float>(book.FlipbookDivideX * book.FlipbookDivideY);
  float now = std::floor(number), then = now + 1;
  if (book.UVLoopType == 0) { if (then >= all) now = then = all - 1; }
  else {
    const bool turns = book.UVLoopType == 2;
    for (float* one : {&now, &then}) { const bool back = turns && std::fmod(std::floor(*one / all), 2.0f) == 1; *one = std::fmod(*one, all); if (back) *one = all - 1 - *one; }
  }
  const auto place = [&book](float one) { const int n = static_cast<int>(one); return std::array{static_cast<float>(n % book.FlipbookDivideX) * book.OneSizeX, static_cast<float>(n / book.FlipbookDivideX) * book.OneSizeY}; };
  const auto a = place(now), b = place(then);
  return {uv[0] - a[0] + b[0], uv[1] - a[1] + b[1], number - std::floor(number)};
}

/** As in effect.frag. */
struct Told {
  std::array<float, 4> light{}, soft{}, edge{};
  float edgeFrom = 0, edgeMuch = 1, movesMuch = 0, otherMuch = 0;
  std::array<float, 4> rim{}, rimFrom{}, rimTo{}, ahead{};
  std::array<float, 2> screen{}; float bends = 0, more = 1;
  std::int32_t mix = 1, blends = -1, lit = 0, slides = 0;
};
std::array<float, 4> parts(const efk::Color& c) { return {static_cast<float>(c.R) / 255, static_cast<float>(c.G) / 255, static_cast<float>(c.B) / 255, static_cast<float>(c.A) / 255}; }

}  // namespace

struct Effects::Inside {
  explicit Inside(Window& window_) : window(window_), problem(std::make_shared<std::string>()), painter(efk::RefPtr<Painter>(new Painter(window_, problem))), manager(efk::Manager::Create(8000)) {
    manager->SetCoordinateSystem(efk::CoordinateSystem::RH);
    manager->SetSpriteRenderer(painter->CreateSpriteRenderer());
    manager->SetRibbonRenderer(painter->CreateRibbonRenderer());
    manager->SetRingRenderer(painter->CreateRingRenderer());
    manager->SetTrackRenderer(painter->CreateTrackRenderer());
    manager->SetModelRenderer(painter->CreateModelRenderer());
    manager->SetTextureLoader(painter->CreateTextureLoader());
    manager->SetModelLoader(painter->CreateModelLoader());
    manager->SetCurveLoader(efk::MakeRefPtr<efk::CurveLoader>());
    manager->SetGpuParticleFactory(efk::MakeRefPtr<NoCardParticles>(problem));
    white = painter->GetImpl()->GetProxyTexture(efr::ProxyTextureType::White);
    even = painter->GetImpl()->GetProxyTexture(efr::ProxyTextureType::Normal);
    Drawn how{.corners = Drawn::Corners::Triangles, .over = Drawn::Over::Cover, .cornerTextures = 1, .colourTextures = 9};
    covers = window.program(CORNERS, COLOURS, how);
    how.over = Drawn::Over::Tint;
    tints = window.program(CORNERS, COLOURS, how);
  }

  Window& window;
  Problem problem;
  efk::RefPtr<Painter> painter;
  efk::ManagerRef manager;
  efk::Backend::TextureRef white, even;
  Program covers{}, tints{};
  std::vector<std::pair<std::string, efk::EffectRef>> effects;
  std::map<int, std::unique_ptr<How>> playing;
  std::optional<Texture> corners; int rows = 0;
  std::vector<std::array<float, 4>> numbers;

  void place(int one, const How& how) {
    manager->SetLocation(one, theirs(how.at));
    manager->SetRotation(one, {0, 1, 0}, how.turned);
    manager->SetScale(one, how.size, how.size, how.size);
  }

  /** Adds up what light is given by what was gathered. */
  void add() {
    struct Sum { Vec3 light{}, at{}; float all = 0, far = 0; };
    std::map<const void*, Sum> sums;
    const auto& points = painter->gather.points;
    for (const Batch& batch : painter->gather.batches) {
      const Sort& sort = batch.sort;
      if (sort.Distortion || sort.MaterialType != efk::RendererMaterialType::Default || sort.AlphaBlend == efk::AlphaBlendType::Sub || sort.AlphaBlend == efk::AlphaBlendType::Mul) continue;
      const Sheet* sheet = sort.Collector.TextureCount > 0 && sort.Collector.Textures[0] != nullptr ? static_cast<const Sheet*>(sort.Collector.Textures[0].Get()) : nullptr;
      const float much = static_cast<const How*>(sort.HandleUserData)->shines * sort.EmissiveScaling;
      Sum& sum = sums[sort.HandleUserData];
      for (std::size_t k = batch.first; k + 3 < batch.first + batch.many; k += 4) {
        const Point* four = &points[k];
        const auto at = [four](int n) { return ours(four[n].Pos.X, four[n].Pos.Y, four[n].Pos.Z); };
        const Vec3 a = at(0), b = at(1), c = at(2), d = at(3), middle = (a + b + c + d) * 0.25f;
        float low[2] = {1e9f, 1e9f}, top[2] = {-1e9f, -1e9f}; Vec3 tint{};
        for (int n = 0; n < 4; n++) {
          const auto& col = four[n].Col;
          tint += Vec3{lightOf(static_cast<float>(col.R) / 255), lightOf(static_cast<float>(col.G) / 255), lightOf(static_cast<float>(col.B) / 255)} * (static_cast<float>(col.A) / (4 * 255));
          for (int way = 0; way < 2; way++) { low[way] = std::min(low[way], four[n].UV[way]); top[way] = std::max(top[way], four[n].UV[way]); }
        }
        const float area = 0.5f * (length(cross(b - a, c - a)) + length(cross(b - d, c - d)));
        const Vec3 light = tint * (sheet ? sheet->shining(low[0], low[1], top[0], top[1]) : Vec3{1, 1, 1}) * (area * much);
        const float part = light.x + light.y + light.z;
        sum.light += light; sum.at += middle * part; sum.all += part; sum.far += part * std::sqrt(area);
      }
    }
    gives.clear();
    for (const auto& [one, how] : playing) if (const auto its = sums.find(how.get()); its != sums.end() && its->second.all > 0)
      gives.push_back({one, its->second.at * (1 / its->second.all), 0.3f * its->second.far / its->second.all, its->second.light});
  }
  std::vector<Gives> gives;
  /** What light everything that burns gives a small thing in the air there. */
  Vec3 near(Vec3 at) const {
    Vec3 sum{};
    for (const Gives& one : gives) { const Vec3 off = one.at - at; sum += one.light * (0.16f / (dot(off, off) + one.wide * one.wide + 0.02f)); }       // 0.16, half of what a white wall gives back: it gets it from one side, and gives it back every way
    return sum;
  }

  /** What was gathered, as the shader reads it. */
  void write() {
    const auto& points = painter->gather.points;
    const std::size_t lines = (points.size() + ACROSS - 1) / ACROSS;
    numbers.assign(lines * ACROSS * EACH, {});
    for (const Batch& batch : painter->gather.batches) for (std::size_t k = batch.first; k < batch.first + batch.many; k++) {
      const Point& one = points[k];
      const bool lit = batch.sort.MaterialType == efk::RendererMaterialType::Lighting;
      std::array<float, 4>* into = &numbers[k * EACH];
      const auto way = [](const efr::VertexColor& c) { return ours(static_cast<float>(c.R) / 127.5f - 1, static_cast<float>(c.G) / 127.5f - 1, static_cast<float>(c.B) / 127.5f - 1); };
      const Vec3 at = ours(one.Pos.X, one.Pos.Y, one.Pos.Z), up = way(one.Normal), along = way(one.Tangent);
      const auto next = after(batch.sort.Flipbook, one.FlipbookIndexAndNextRate, one.UV);
      into[0] = {at.x, at.y, at.z, 0};
      const Vec3 fire = lit ? near(at) : Vec3{};
      into[1] = {static_cast<float>(one.Col.R) / 255, static_cast<float>(one.Col.G) / 255, static_cast<float>(one.Col.B) / 255, static_cast<float>(one.Col.A) / 255};
      into[2] = {one.UV[0], one.UV[1], one.AlphaUV[0], one.AlphaUV[1]};
      into[3] = {one.UVDistortionUV[0], one.UVDistortionUV[1], one.BlendUV[0], one.BlendUV[1]};
      into[4] = {one.BlendAlphaUV[0], one.BlendAlphaUV[1], one.BlendUVDistortionUV[0], one.BlendUVDistortionUV[1]};
      into[5] = {up.x, up.y, up.z, batch.sort.IsAlphaCuttoffEnabled ? one.AlphaThreshold : 0};
      into[6] = {along.x, along.y, along.z, one.Tangent.A > 127 ? 1.0f : -1.0f};
      into[7] = {next[0], next[1], next[2], 0};
      into[8] = {fire.x, fire.y, fire.z, 0};
    }
    if (!corners || rows < static_cast<int>(lines)) {
      if (corners) window.drop(*corners);
      rows = std::max(static_cast<int>(lines), 2 * rows);
      corners = window.texture({.width = ACROSS * EACH, .height = rows, .dots = Dots::Numbers});
    }
  }

  void paint(Picture& picture, const Batch& batch, const Eye& eye, const Mat4& view, Texture far, Texture spare, float usual) const {
    const Sort& sort = batch.sort;
    const How& how = *static_cast<const How*>(sort.HandleUserData);
    const bool lit = sort.MaterialType == efk::RendererMaterialType::Lighting, bend = sort.Distortion, tint = !bend && (sort.AlphaBlend == efk::AlphaBlendType::Sub || sort.AlphaBlend == efk::AlphaBlendType::Mul);
    Told told;
    const Vec3 light = lit ? how.lit.value_or(Vec3{usual, usual, usual}) : Vec3{how.shines, how.shines, how.shines};
    told.light = {light.x, light.y, light.z, 0};
    const float size = sort.Maginification;
    told.soft = {sort.SoftParticleDistanceFar * size, sort.SoftParticleDistanceNear * size, sort.SoftParticleDistanceNearOffset * size, eye.near};
    told.edge = parts({sort.EdgeColor[0], sort.EdgeColor[1], sort.EdgeColor[2], sort.EdgeColor[3]});
    told.edgeFrom = sort.EdgeThreshold; told.edgeMuch = sort.EdgeColorScaling;
    told.movesMuch = sort.UVDistortionIntensity; told.otherMuch = sort.BlendUVDistortionIntensity;
    if (batch.rim) {
      told.rim = {1, static_cast<float>(batch.falloff.ColorBlendType), batch.falloff.Pow, 0};
      told.rimFrom = parts(batch.falloff.BeginColor); told.rimTo = parts(batch.falloff.EndColor);
    }
    const Vec3 ahead = unit(eye.ahead);
    told.ahead = {ahead.x, ahead.y, ahead.z, 0};
    told.screen = screen;
    told.bends = bend ? sort.DistortionIntensity : 0;
    told.more = sort.EmissiveScaling;
    told.mix = static_cast<std::int32_t>(sort.AlphaBlend);
    told.lit = lit; told.slides = sort.Flipbook.EnableInterpolation;

    // Its own pictures; one that does not use all of them has fewer.
    const auto& all = sort.Collector;
    const bool plain = sort.MaterialType == efk::RendererMaterialType::Default, more = all.TextureCount >= (plain ? 6 : 7);
    const auto read = [&all, this](std::size_t at, bool there, bool colours) {
      const efk::Backend::TextureRef& one = there && all.Textures[at] != nullptr ? all.Textures[at] : colours ? white : even;
      return Read{static_cast<const Sheet*>(one.Get())->its, there && all.TextureWrapTypes[at] == efk::TextureWrapType::Clamp ? Reads::Once : Reads::Repeated};
    };
    const std::size_t from = plain ? 1 : 2;
    told.blends = more ? sort.TextureBlendType : -1;
    if (!more || all.Textures[from + 1] == even) told.movesMuch = 0;             // 128 is not quite the middle
    if (!more || all.Textures[from + 4] == even) told.otherMuch = 0;
    const std::array textures{read(0, true, true), read(1, lit, false), read(from, more, true), read(from + 1, more, false), read(from + 2, more, true), read(from + 3, more, true), read(from + 4, more, false),
      Read{far, Reads::Exact}, Read{spare, Reads::Once}};

    struct { Mat4 view; std::int32_t first; std::array<std::int32_t, 3> rest; } where{view, static_cast<std::int32_t>(batch.first), {}};
    picture.use(tint ? tints : covers);
    picture.forCorners(0, &where, sizeof where);
    picture.cornerTextures(0, std::array{Read{*corners, Reads::Exact}});
    picture.forColours(0, &told, sizeof told);
    picture.colourTextures(0, textures);
    picture.draw(static_cast<std::uint32_t>(batch.many / 4 * 6));
  }
  std::array<float, 2> screen{};
};

Effects::Effects(Window& window) : inside(std::make_unique<Inside>(window)) {}
Effects::~Effects() = default;

int Effects::load(const std::string& path) {
  auto& all = inside->effects;
  for (std::size_t k = 0; k < all.size(); k++) if (all[k].first == path) return static_cast<int>(k);
  inside->problem->clear();
  std::u16string name(path.size() + 1, u'\0');
  efk::ConvertUtf8ToUtf16(name.data(), static_cast<int32_t>(name.size()), path.c_str());
  const efk::EffectRef made = efk::Effect::Create(inside->manager, name.c_str());
  if (made == nullptr) throw std::runtime_error(path + " is no effect that can be read");
  if (made->GetMaterialCount() > 0) throw std::runtime_error(path + " can't be used: it has materials of its own");
  if (!inside->problem->empty()) throw std::runtime_error(path + " can't be used: " + *inside->problem);
  all.emplace_back(path, made);
  return static_cast<int>(all.size()) - 1;
}

int Effects::play(int effect, const How& how) {
  const int one = inside->manager->Play(inside->effects.at(static_cast<std::size_t>(effect)).second, theirs(how.at));
  if (one < 0) return one;
  auto& kept = inside->playing[one] = std::make_unique<How>(how);
  inside->manager->SetUserData(one, kept.get());
  inside->place(one, how);
  return one;
}

void Effects::change(int one, const How& how) {
  const auto its = inside->playing.find(one);
  if (its == inside->playing.end()) return;
  *its->second = how;
  inside->place(one, how);
}

void Effects::end(int one) { if (plays(one)) inside->manager->StopRoot(one); }
void Effects::stop(int one) { if (plays(one)) inside->manager->StopEffect(one); }
bool Effects::plays(int one) const { return inside->playing.contains(one); }
bool Effects::any() const { return !inside->playing.empty(); }
const std::vector<Effects::Gives>& Effects::gives() const { return inside->gives; }

void Effects::update(float seconds) {
  if (!any()) return;
  inside->manager->Update(std::min(seconds, 0.25f) * 60);
  std::erase_if(inside->playing, [this](const auto& one) { return !inside->manager->Exists(one.first); });
}

void Effects::draw(Frame& frame, const Eye& eye, Texture on, Texture far, Texture spare, float usual) {
  if (!any()) { inside->gives.clear(); return; }
  Inside& in = *inside;
  Painter& painter = *in.painter.Get();
  painter.gather = {};

  // The eye as Effekseer wants it: its y up, and looking along its -z.
  const float wide = 1 / length(eye.right), high = 1 / length(eye.up), near = eye.near, most = 1000;
  const efk::Vector3D at = theirs(eye.at), right = theirs(unit(eye.right)), up = theirs(unit(eye.up)), ahead = theirs(unit(eye.ahead));
  efk::Matrix44 camera, lens;
  const std::array rows{std::array{right.X, up.X, -ahead.X}, std::array{right.Y, up.Y, -ahead.Y}, std::array{right.Z, up.Z, -ahead.Z}};
  for (std::size_t r = 0; r < 3; r++) for (std::size_t c = 0; c < 3; c++) camera.Values[r][c] = rows[r][c];
  camera.Values[3][0] = -efk::Vector3D::Dot(right, at); camera.Values[3][1] = -efk::Vector3D::Dot(up, at); camera.Values[3][2] = efk::Vector3D::Dot(ahead, at);
  lens.Values[0][0] = wide; lens.Values[1][1] = high; lens.Values[2][2] = most / (near - most); lens.Values[2][3] = -1; lens.Values[3][2] = near * most / (near - most); lens.Values[3][3] = 0;
  painter.SetCameraMatrix(camera);
  painter.SetProjectionMatrix(lens);
  efk::Manager::DrawParameter how;
  efk::Matrix44::Mul(how.ViewProjectionMatrix, camera, lens);
  how.ZNear = 0; how.ZFar = 1;
  how.CameraPosition = at; how.CameraFrontDirection = ahead;
  how.IsSortingEffectsEnabled = true;
  in.manager->Draw(how);
  const auto& batches = painter.gather.batches;
  in.add();
  if (painter.gather.points.empty()) return;

  in.write();
  frame.fill(*in.corners, in.numbers.data(), in.numbers.size() * sizeof in.numbers[0], static_cast<int>(in.numbers.size() / (ACROSS * EACH)));
  const TextureLook look = in.window.about(on);
  in.screen = {static_cast<float>(look.width), static_cast<float>(look.height)};
  const Mat4 view = viewOf(eye);
  for (std::size_t from = 0; from < batches.size();) {             // all at once, but what bends what is behind it needs a copy of that
    std::size_t to = from + 1;
    if (batches[from].sort.Distortion) frame.copy(on, spare, 0);
    else while (to < batches.size() && !batches[to].sort.Distortion) to++;
    frame.draw({.colour = on}, [&](Picture& picture) { for (std::size_t k = from; k < to; k++) if (batches[k].many) in.paint(picture, batches[k], eye, view, far, spare, usual); });
    from = to;
  }
}

}  // namespace engine
