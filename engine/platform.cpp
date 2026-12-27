// platform.h with SDL3: Linux and Windows, and later wherever else SDL3 runs. Nothing outside this file knows about SDL.
#include "engine/platform.h"

#include <SDL3/SDL.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <vector>

namespace engine {

namespace {

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error(what + ": " + SDL_GetError()); }

#ifdef NDEBUG
constexpr bool CHECKED = false;
#else
constexpr bool CHECKED = true;                    // the graphics driver says what we do wrong; slower
#endif

/** Which of our keys it is; Key::Count for all others. */
Key keyOf(SDL_Scancode code) {
  switch (code) {
    case SDL_SCANCODE_W: return Key::W;
    case SDL_SCANCODE_A: return Key::A;
    case SDL_SCANCODE_S: return Key::S;
    case SDL_SCANCODE_D: return Key::D;
    case SDL_SCANCODE_Q: return Key::Q;
    case SDL_SCANCODE_E: return Key::E;
    case SDL_SCANCODE_F: return Key::F;
    case SDL_SCANCODE_T: return Key::T;
    case SDL_SCANCODE_R: return Key::R;
    case SDL_SCANCODE_UP: return Key::Up;
    case SDL_SCANCODE_DOWN: return Key::Down;
    case SDL_SCANCODE_LEFT: return Key::Left;
    case SDL_SCANCODE_RIGHT: return Key::Right;
    case SDL_SCANCODE_B: return Key::B;
    case SDL_SCANCODE_C: return Key::C;
    case SDL_SCANCODE_G: return Key::G;
    case SDL_SCANCODE_H: return Key::H;
    case SDL_SCANCODE_I: return Key::I;
    case SDL_SCANCODE_J: return Key::J;
    case SDL_SCANCODE_K: return Key::K;
    case SDL_SCANCODE_L: return Key::L;
    case SDL_SCANCODE_M: return Key::M;
    case SDL_SCANCODE_N: return Key::N;
    case SDL_SCANCODE_O: return Key::O;
    case SDL_SCANCODE_P: return Key::P;
    case SDL_SCANCODE_U: return Key::U;
    case SDL_SCANCODE_V: return Key::V;
    case SDL_SCANCODE_X: return Key::X;
    case SDL_SCANCODE_Y: return Key::Y;
    case SDL_SCANCODE_Z: return Key::Z;
    case SDL_SCANCODE_0: return Key::Zero;
    case SDL_SCANCODE_1: return Key::One;
    case SDL_SCANCODE_2: return Key::Two;
    case SDL_SCANCODE_3: return Key::Three;
    case SDL_SCANCODE_4: return Key::Four;
    case SDL_SCANCODE_5: return Key::Five;
    case SDL_SCANCODE_6: return Key::Six;
    case SDL_SCANCODE_7: return Key::Seven;
    case SDL_SCANCODE_8: return Key::Eight;
    case SDL_SCANCODE_9: return Key::Nine;
    case SDL_SCANCODE_ESCAPE: return Key::Escape;
    case SDL_SCANCODE_RETURN: return Key::Enter;
    case SDL_SCANCODE_TAB: return Key::Tab;
    case SDL_SCANCODE_BACKSPACE: return Key::Back;
    case SDL_SCANCODE_DELETE: return Key::Delete;
    case SDL_SCANCODE_HOME: return Key::Home;
    case SDL_SCANCODE_END: return Key::End;
    case SDL_SCANCODE_PAGEUP: return Key::PageUp;
    case SDL_SCANCODE_PAGEDOWN: return Key::PageDown;
    case SDL_SCANCODE_EQUALS: return Key::Plus;
    case SDL_SCANCODE_MINUS: return Key::Minus;
    case SDL_SCANCODE_LALT: case SDL_SCANCODE_RALT: return Key::Alt;
    case SDL_SCANCODE_SPACE: return Key::Space;
    case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return Key::Shift;
    case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return Key::Control;
    default: return Key::Count;
  }
}

SDL_GPUTextureFormat formatOf(Dots dots) {
  switch (dots) {
    case Dots::Screen: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
    case Dots::Plain: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    case Dots::Window: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    case Dots::Pair: return SDL_GPU_TEXTUREFORMAT_R8G8_UNORM;
    case Dots::One: return SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    case Dots::PressedScreen: return SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB;
    case Dots::PressedPlain: return SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM;
    case Dots::PressedPair: return SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM;
    case Dots::PressedOne: return SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM;
    case Dots::Light: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case Dots::Way: return SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
    case Dots::Far: return SDL_GPU_TEXTUREFORMAT_R16_FLOAT;
    case Dots::Number: return SDL_GPU_TEXTUREFORMAT_R32_FLOAT;
    case Dots::Numbers: return SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    case Dots::Depth: return SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
  }
  return SDL_GPU_TEXTUREFORMAT_INVALID;
}
SDL_GPUSampleCount samplesOf(int many) { return many >= 8 ? SDL_GPU_SAMPLECOUNT_8 : many >= 4 ? SDL_GPU_SAMPLECOUNT_4 : many >= 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1; }

struct Shape { SDL_GPUBuffer *corners = nullptr, *triangles = nullptr; std::size_t bytes = 0; };
struct Sheet { SDL_GPUTexture* texture; TextureLook look; };

/** What the graphics card keeps for us, by number. */
struct Kept {
  std::vector<SDL_GPUGraphicsPipeline*> programs;
  std::vector<Shape> meshes;
  std::vector<Sheet> textures;
  std::array<SDL_GPUSampler*, 4> samplers{};      // for each of Reads
};

class Drawing final : public Picture {
public:
  Drawing(SDL_GPUCommandBuffer* work_, SDL_GPURenderPass* pass_, const Kept& kept_) : work(work_), pass(pass_), kept(kept_) {}
  void use(Program program) override { SDL_BindGPUGraphicsPipeline(pass, kept.programs.at(program.number)); }
  void use(Mesh mesh) override {
    const Shape& one = kept.meshes.at(mesh.number);
    const SDL_GPUBufferBinding corners{one.corners, 0}, triangles{one.triangles, 0};
    if (one.corners) SDL_BindGPUVertexBuffers(pass, 0, &corners, 1);
    SDL_BindGPUIndexBuffer(pass, &triangles, SDL_GPU_INDEXELEMENTSIZE_32BIT);
  }
  void forCorners(std::uint32_t block, const void* values, std::size_t size) override { SDL_PushGPUVertexUniformData(work, block, values, static_cast<Uint32>(size)); }
  void forColours(std::uint32_t block, const void* values, std::size_t size) override { SDL_PushGPUFragmentUniformData(work, block, values, static_cast<Uint32>(size)); }
  void cornerTextures(std::uint32_t first, std::span<const Read> textures) override { const auto all = bound(textures); SDL_BindGPUVertexSamplers(pass, first, all.data(), static_cast<Uint32>(textures.size())); }
  void colourTextures(std::uint32_t first, std::span<const Read> textures) override { const auto all = bound(textures); SDL_BindGPUFragmentSamplers(pass, first, all.data(), static_cast<Uint32>(textures.size())); }
  void draw(std::uint32_t corners) override { SDL_DrawGPUPrimitives(pass, corners, 1, 0, 0); }
  void draw(std::uint32_t from, std::uint32_t corners, std::uint32_t times) override { SDL_DrawGPUIndexedPrimitives(pass, corners, times, from, 0, 0); }

private:
  std::array<SDL_GPUTextureSamplerBinding, 16> bound(std::span<const Read> textures) const {
    std::array<SDL_GPUTextureSamplerBinding, 16> all{};
    for (std::size_t k = 0; k < textures.size(); k++) all.at(k) = {kept.textures.at(textures[k].texture.number).texture, kept.samplers.at(static_cast<std::size_t>(textures[k].how))};
    return all;
  }
  SDL_GPUCommandBuffer* work;
  SDL_GPURenderPass* pass;
  const Kept& kept;
};

class Working final : public Frame {
public:
  using Pack = std::function<SDL_GPUTransferBuffer*(const void*, std::size_t)>;
  Working(SDL_GPUDevice* card_, SDL_GPUCommandBuffer* work_, const Kept& kept_, Pack pack_) : card(card_), work(work_), kept(kept_), pack(std::move(pack_)) {}
  void draw(const Place& place, const std::function<void(Picture&)>& paint) override {
    std::array<SDL_GPUColorTargetInfo, 4> colours{};
    SDL_GPUColorTargetInfo& colour = colours[0];
    SDL_GPUDepthStencilTargetInfo depth{};
    if (place.colour) {
      colour.texture = kept.textures.at(place.colour->number).texture;
      if (place.resolved && (place.layer || place.level)) throw std::runtime_error("SDL 3.4 always resolves into the first layer: resolve into a flat picture and copy that");
      colour.layer_or_depth_plane = static_cast<Uint32>(place.layer);
      colour.mip_level = static_cast<Uint32>(place.level);
      if (place.clear) colour.clear_color = {(*place.clear)[0], (*place.clear)[1], (*place.clear)[2], (*place.clear)[3]};
      colour.load_op = place.clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
      colour.store_op = place.resolved ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
      if (place.resolved) colour.resolve_texture = kept.textures.at(place.resolved->number).texture;
    }
    for (std::size_t k = 1; k < static_cast<std::size_t>(place.layers); k++) { colours.at(k) = colour; colours.at(k).layer_or_depth_plane += static_cast<Uint32>(k); }
    if (place.depth) {
      depth.texture = kept.textures.at(place.depth->number).texture;
      depth.load_op = place.clearDepth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
      depth.store_op = place.keepDepth ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE;
      depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE; depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    }
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(work, colours.data(), place.colour ? static_cast<Uint32>(place.layers) : 0, place.depth ? &depth : nullptr);
    if (!pass) fail("The graphics card can't draw there");
    if (place.area[2]) {
      const SDL_GPUViewport part{static_cast<float>(place.area[0]), static_cast<float>(place.area[1]), static_cast<float>(place.area[2]), static_cast<float>(place.area[3]), 0, 1};
      const SDL_Rect within{place.area[0], place.area[1], place.area[2], place.area[3]};
      SDL_SetGPUViewport(pass, &part);
      SDL_SetGPUScissor(pass, &within);
    }
    Drawing drawing(work, pass, kept);
    paint(drawing);
    SDL_EndGPURenderPass(pass);
  }
  void smaller(Texture texture) override { SDL_GenerateMipmapsForGPUTexture(work, kept.textures.at(texture.number).texture); }
  void fill(Texture texture, const void* dots, std::size_t bytes, int rows) override {
    const Sheet& sheet = kept.textures.at(texture.number);
    const Uint32 wide = static_cast<Uint32>(sheet.look.width);
    const SDL_GPUTextureTransferInfo from{pack(dots, bytes), 0, wide, static_cast<Uint32>(rows)};
    SDL_GPUTextureRegion to{};
    to.texture = sheet.texture; to.w = wide; to.h = static_cast<Uint32>(rows); to.d = 1;
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(work);
    SDL_UploadToGPUTexture(pass, &from, &to, true);              // cycled: the card may still read the last one
    SDL_EndGPUCopyPass(pass);
    SDL_ReleaseGPUTransferBuffer(card, from.transfer_buffer);
  }
  void copy(Texture from, Texture to, int layer) override {
    const Sheet& sheet = kept.textures.at(from.number);
    SDL_GPUTextureLocation there{}, here{};
    there.texture = sheet.texture; here.texture = kept.textures.at(to.number).texture; here.layer = static_cast<Uint32>(layer);
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(work);
    SDL_CopyGPUTextureToTexture(pass, &there, &here, static_cast<Uint32>(sheet.look.width), static_cast<Uint32>(sheet.look.height), 1, false);
    SDL_EndGPUCopyPass(pass);
  }
  void show(Texture texture) override { shown = texture; }

  std::optional<Texture> shown;

private:
  SDL_GPUDevice* card;
  SDL_GPUCommandBuffer* work;
  const Kept& kept;
  Pack pack;
};

}  // namespace

File::File(const std::string& path) : name(path), stream(SDL_IOFromFile(path.c_str(), "rb")) {
  if (!stream) fail(path + " can't be opened");
}
File::~File() {
  if (!laid.empty()) munmap(const_cast<std::uint8_t*>(laid.data()), laid.size());
  SDL_CloseIO(static_cast<SDL_IOStream*>(stream));
}

std::uint64_t File::size() const {
  const Sint64 bytes = SDL_GetIOSize(static_cast<SDL_IOStream*>(stream));
  if (bytes < 0) fail(name + " can't be read");
  return static_cast<std::uint64_t>(bytes);
}

void File::read(std::uint64_t from, void* into, std::size_t bytes) {
  if (!bytes) return;
  SDL_IOStream* one = static_cast<SDL_IOStream*>(stream);
  if (SDL_SeekIO(one, static_cast<Sint64>(from), SDL_IO_SEEK_SET) < 0 || SDL_ReadIO(one, into, bytes) != bytes) fail(name + " ends too early or can't be read");
}

std::vector<std::uint8_t> File::all() {
  std::vector<std::uint8_t> bytes(size());
  read(0, bytes.data(), bytes.size());
  return bytes;
}

// Another system than Linux needs its own way here.
std::int64_t changed(const std::string& path) {
  std::error_code none;
  const auto when = std::filesystem::last_write_time(path, none);
  return none ? 0 : static_cast<std::int64_t>(when.time_since_epoch().count());
}

std::vector<std::string> filesIn(const std::string& folder, const std::string& ending) {
  std::vector<std::string> found;
  std::error_code none;
  for (const auto& one : std::filesystem::directory_iterator(folder, none)) if (one.path().string().ends_with(ending)) found.push_back(one.path().string());
  std::sort(found.begin(), found.end());
  return found;
}

std::string besides(const std::string& name) {
  std::error_code none;
  return (std::filesystem::read_symlink("/proc/self/exe", none).parent_path() / name).string();
}

void* partOf(const std::string& library, const char* name) {
  // The same file is never loaded twice, so each time it gets a name of its own. That one is not needed once it is loaded.
  static int times = 0;
  std::error_code none;
  const std::filesystem::path copy = std::filesystem::temp_directory_path(none) / ("engine-" + std::to_string(getpid()) + "-" + std::to_string(times++) + ".so");
  if (!std::filesystem::copy_file(library, copy, std::filesystem::copy_options::overwrite_existing, none)) return nullptr;
  void* const all = dlopen(copy.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!all) SDL_Log("%s can't be used: %s", library.c_str(), dlerror());
  std::filesystem::remove(copy, none);
  return all ? dlsym(all, name) : nullptr;
}

std::span<const std::uint8_t> File::open() {
  if (!laid.empty()) return laid;
  const std::size_t bytes = size();
  const int file = ::open(name.c_str(), O_RDONLY | O_CLOEXEC);
  void* there = file < 0 || !bytes ? MAP_FAILED : mmap(nullptr, bytes, PROT_READ, MAP_SHARED, file, 0);
  if (file >= 0) ::close(file);
  if (there == MAP_FAILED) throw std::runtime_error(name + " can't be read");
  return laid = {static_cast<const std::uint8_t*>(there), bytes};
}

// Cleans up after itself, also when only half of it could be made.
struct Window::Inside {
  SDL_Window* window = nullptr;
  SDL_GPUDevice* card = nullptr;
  SDL_Gamepad* pad = nullptr;
  bool claimed = false, full = false;
  Kept kept;
  int wide = 0, high = 0;                         // when hidden
  // Pictures come back through these, a few at once. room: how much fits; done: when it is there.
  struct Fetch { SDL_GPUTransferBuffer* into = nullptr; Uint32 room = 0, bytes = 0; SDL_GPUFence* done = nullptr; };
  std::array<Fetch, 3> fetches{}; std::size_t oldest = 0, underway = 0;
  Input input;
  std::size_t used = 0;                            // bytes on the graphics card

  // On its way to the graphics card, with the next frame.
  struct Parcel {
    SDL_GPUTransferBuffer* from;
    Shape mesh;
    Uint32 corners, triangles;                    // bytes
    SDL_GPUTexture* texture;
    Uint32 wide, high, deep, layer, level;
    bool smaller;
  };
  std::vector<Parcel> parcels;

  ~Inside() {
    if (pad) SDL_CloseGamepad(pad);
    if (card) {
      SDL_WaitForGPUIdle(card);
      for (const Fetch& one : fetches) { if (one.done) SDL_ReleaseGPUFence(card, one.done); if (one.into) SDL_ReleaseGPUTransferBuffer(card, one.into); }
      for (const Parcel& one : parcels) SDL_ReleaseGPUTransferBuffer(card, one.from);
      for (SDL_GPUGraphicsPipeline* one : kept.programs) SDL_ReleaseGPUGraphicsPipeline(card, one);
      for (const Shape& one : kept.meshes) { SDL_ReleaseGPUBuffer(card, one.corners); SDL_ReleaseGPUBuffer(card, one.triangles); }
      for (const Sheet& one : kept.textures) if (one.texture) SDL_ReleaseGPUTexture(card, one.texture);
      for (SDL_GPUSampler* one : kept.samplers) if (one) SDL_ReleaseGPUSampler(card, one);
      if (claimed) SDL_ReleaseWindowFromGPUDevice(card, window);
      SDL_DestroyGPUDevice(card);
    }
    if (window) { SDL_DestroyWindow(window); SDL_QuitSubSystem(SDL_INIT_GAMEPAD); }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);            // only this: there may be sound still, or another window
  }

  /** Takes the first controller there is, if it has none. */
  void findPad() {
    if (pad) return;
    int many = 0;
    SDL_JoystickID* all = SDL_GetGamepads(&many);
    for (int k = 0; k < many && !pad; k++) pad = SDL_OpenGamepad(all[k]);
    SDL_free(all);
  }

  void hold(bool Input::* which, bool on) {
    if (on == input.*which) return;
    input.*which = on;
    if (!SDL_SetWindowRelativeMouseMode(window, input.look || input.turn)) SDL_Log("The pointer can't be held in place: %s", SDL_GetError());
  }

  SDL_GPUSampler* sampler(Reads how) {
    const bool exact = how == Reads::Exact;
    SDL_GPUSamplerCreateInfo about{};
    about.min_filter = about.mag_filter = exact ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
    about.mipmap_mode = exact ? SDL_GPU_SAMPLERMIPMAPMODE_NEAREST : SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    about.address_mode_u = how == Reads::Repeated || how == Reads::Round ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    about.address_mode_v = about.address_mode_w = how == Reads::Repeated ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    about.max_lod = 1000;
    about.enable_anisotropy = !exact;
    about.max_anisotropy = 8;
    SDL_GPUSampler* made = SDL_CreateGPUSampler(card, &about);
    if (!made) fail("The graphics card can't look at pictures");
    return made;
  }

  /** Fills a parcel with one or two lots of bytes. */
  SDL_GPUTransferBuffer* pack(const void* first, std::size_t many, const void* second, std::size_t more) {
    const SDL_GPUTransferBufferCreateInfo about{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, static_cast<Uint32>(many + more), 0};
    SDL_GPUTransferBuffer* made = SDL_CreateGPUTransferBuffer(card, &about);
    if (!made) fail("No memory left to send things to the graphics card");
    void* into = SDL_MapGPUTransferBuffer(card, made, false);
    if (!into) fail("Things can't be sent to the graphics card");
    SDL_memcpy(into, first, many);
    if (more) SDL_memcpy(static_cast<Uint8*>(into) + many, second, more);
    SDL_UnmapGPUTransferBuffer(card, made);
    return made;
  }

  SDL_GPUBuffer* buffer(SDL_GPUBufferUsageFlags use, std::size_t bytes) {
    const SDL_GPUBufferCreateInfo about{use, static_cast<Uint32>(bytes), 0};
    SDL_GPUBuffer* made = SDL_CreateGPUBuffer(card, &about);
    if (!made) fail("The graphics card has no memory left for a shape");
    return made;
  }

  void sendParcels() {
    if (parcels.empty()) return;
    SDL_GPUCommandBuffer* work = SDL_AcquireGPUCommandBuffer(card);
    if (!work) fail("The graphics card takes no work");
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(work);
    for (const Parcel& one : parcels) {
      if (one.texture) {
        const SDL_GPUTextureTransferInfo from{one.from, 0, one.wide, one.high};
        SDL_GPUTextureRegion to{};
        to.texture = one.texture; to.mip_level = one.level; to.layer = one.layer; to.w = one.wide; to.h = one.high; to.d = one.deep;
        SDL_UploadToGPUTexture(pass, &from, &to, false);
        continue;
      }
      const SDL_GPUTransferBufferLocation corners{one.from, 0}, triangles{one.from, one.corners};
      const SDL_GPUBufferRegion toCorners{one.mesh.corners, 0, one.corners}, toTriangles{one.mesh.triangles, 0, one.triangles};
      if (one.corners) SDL_UploadToGPUBuffer(pass, &corners, &toCorners, false);
      SDL_UploadToGPUBuffer(pass, &triangles, &toTriangles, false);
    }
    SDL_EndGPUCopyPass(pass);
    for (const Parcel& one : parcels) {
      if (one.texture && one.smaller) SDL_GenerateMipmapsForGPUTexture(work, one.texture);
      SDL_ReleaseGPUTransferBuffer(card, one.from);
    }
    parcels.clear();
    if (!SDL_SubmitGPUCommandBuffer(work)) fail("Things can't be sent to the graphics card");
  }

  SDL_GPUShader* half(std::span<const std::uint32_t> code, SDL_GPUShaderStage stage, int textures, int values) {
    SDL_GPUShaderCreateInfo about{};
    about.code = reinterpret_cast<const Uint8*>(code.data());
    about.code_size = code.size_bytes();
    about.entrypoint = "main";
    about.format = SDL_GPU_SHADERFORMAT_SPIRV;
    about.stage = stage;
    about.num_uniform_buffers = static_cast<Uint32>(values);
    about.num_samplers = static_cast<Uint32>(textures);
    SDL_GPUShader* made = SDL_CreateGPUShader(card, &about);
    if (!made) fail("The graphics card does not take a shader");
    return made;
  }
};

struct Sounding::Inside {
  std::function<void(float*, int)> make;
  std::vector<float> pairs;
  SDL_AudioStream* stream = nullptr;
  static void SDLCALL more(void* self, SDL_AudioStream* stream, int wanted, int) {
    Inside& in = *static_cast<Inside*>(self);
    if (wanted <= 0) return;
    const int many = wanted / static_cast<int>(2 * sizeof(float)) + 1;
    in.pairs.resize(static_cast<std::size_t>(many) * 2);
    in.make(in.pairs.data(), many);
    SDL_PutAudioStreamData(stream, in.pairs.data(), many * static_cast<int>(2 * sizeof(float)));
  }
};

Sounding::Sounding(std::function<void(float*, int)> make) : inside(std::make_unique<Inside>()) {
  inside->make = std::move(make);
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) fail("The system has no sound");
  const SDL_AudioSpec how{SDL_AUDIO_F32, 2, RATE};
  inside->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &how, &Inside::more, inside.get());
  if (!inside->stream) { SDL_QuitSubSystem(SDL_INIT_AUDIO); fail("There is nothing to hear sound with"); }
}
Sounding::~Sounding() { SDL_DestroyAudioStream(inside->stream); SDL_QuitSubSystem(SDL_INIT_AUDIO); }
void Sounding::on(bool on_) { if (on_) SDL_ResumeAudioStreamDevice(inside->stream); else SDL_PauseAudioStreamDevice(inside->stream); }

Window::Window(const std::string& title, int width, int height, bool hidden) : inside(std::make_unique<Inside>()) {
  if (hidden) { SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen"); SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1"); }     // it may be part of another app
  SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, "1");     // looking around goes as fast as the pointer usually does
  if (!SDL_Init(SDL_INIT_VIDEO)) fail("The system gives no window");
  if (!hidden && !SDL_InitSubSystem(SDL_INIT_GAMEPAD)) SDL_Log("No controllers: %s", SDL_GetError());
  if (hidden) { inside->wide = width; inside->high = height; }
  else inside->window = SDL_CreateWindow(title.c_str(), width, height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!hidden && !inside->window) fail("The window could not be made");
  inside->card = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, CHECKED, nullptr);
  if (!inside->card) fail("No graphics card that can be used");
  if (!hidden && !SDL_ClaimWindowForGPUDevice(inside->card, inside->window)) fail("The graphics card can't draw in the window");
  inside->claimed = !hidden;
  for (std::size_t k = 0; k < inside->kept.samplers.size(); k++) inside->kept.samplers[k] = inside->sampler(static_cast<Reads>(k));
  if (!hidden) inside->findPad();
}

Window::~Window() = default;

const Input& Window::input() const { return inside->input; }
bool Window::fullScreen() const { return inside->full; }
void Window::title(const std::string& words) { if (inside->window) SDL_SetWindowTitle(inside->window, words.c_str()); }
void Window::rest(float seconds) { SDL_WaitEventTimeout(nullptr, static_cast<Sint32>(seconds * 1000)); }

int Window::width() const { int wide = inside->wide; if (inside->window) SDL_GetWindowSizeInPixels(inside->window, &wide, nullptr); return wide; }
int Window::height() const { int high = inside->high; if (inside->window) SDL_GetWindowSizeInPixels(inside->window, nullptr, &high); return high; }

float Window::dense() const { const float many = inside->window ? SDL_GetWindowPixelDensity(inside->window) : 1; return many > 0 ? many : 1; }

void Window::size(int width, int height) { inside->wide = std::max(width, 1); inside->high = std::max(height, 1); }

void Window::fullScreen(bool on) {
  if (inside->window && !SDL_SetWindowFullscreen(inside->window, on)) SDL_Log("The window can't change its size: %s", SDL_GetError());
}

bool Window::update() {
  Input& now = inside->input;
  now.fresh.fill(false); now.press = false;
  now.mouseRight = now.mouseDown = now.wheel = 0;
  bool open = true, tapped = false;
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
      case SDL_EVENT_QUIT: open = false; break;
      case SDL_EVENT_KEY_DOWN:
      case SDL_EVENT_KEY_UP:
        if (const Key key = keyOf(event.key.scancode); key != Key::Count && !event.key.repeat) {
          now.keys[static_cast<std::size_t>(key)] = event.key.down;
          if (event.key.down) now.fresh[static_cast<std::size_t>(key)] = true;
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_LEFT) { now.grab = event.button.down; now.press |= event.button.down; }
        if (event.button.button == SDL_BUTTON_RIGHT) {
          if (!event.button.down && tapped) { SDL_PushEvent(&event); return open; }          // down and up at once, as from a touchpad: the up is for the next frame
          inside->hold(&Input::look, event.button.down); tapped = event.button.down;
        }
        if (event.button.button == SDL_BUTTON_MIDDLE) inside->hold(&Input::turn, event.button.down);
        break;
      case SDL_EVENT_MOUSE_MOTION:
        if (now.look || now.turn) { now.mouseRight += event.motion.xrel; now.mouseDown += event.motion.yrel; }
        else { const float dense = SDL_GetWindowPixelDensity(inside->window); now.pointerX = event.motion.x * dense; now.pointerY = event.motion.y * dense; }
        break;
      case SDL_EVENT_MOUSE_WHEEL: now.wheel += event.wheel.y; break;
      case SDL_EVENT_WINDOW_FOCUS_LOST: inside->hold(&Input::look, false); inside->hold(&Input::turn, false); now.grab = false; now.keys.fill(false); break;
      case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: inside->full = true; break;
      case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN: inside->full = false; break;
      case SDL_EVENT_GAMEPAD_ADDED: inside->findPad(); break;
      case SDL_EVENT_GAMEPAD_REMOVED:
        if (inside->pad && SDL_GetGamepadID(inside->pad) == event.gdevice.which) {
          SDL_CloseGamepad(inside->pad);
          inside->pad = nullptr;
          inside->findPad();
        }
        break;
      default: break;
    }
  }
  const auto axis = [this](SDL_GamepadAxis which) { return inside->pad ? std::max(static_cast<float>(SDL_GetGamepadAxis(inside->pad, which)) / 32767.0f, -1.0f) : 0.0f; };
  now.leftRight = axis(SDL_GAMEPAD_AXIS_LEFTX); now.leftUp = -axis(SDL_GAMEPAD_AXIS_LEFTY);
  now.rightRight = axis(SDL_GAMEPAD_AXIS_RIGHTX); now.rightUp = -axis(SDL_GAMEPAD_AXIS_RIGHTY);
  now.leftTrigger = axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER); now.rightTrigger = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
  now.boost = inside->pad && SDL_GetGamepadButton(inside->pad, SDL_GAMEPAD_BUTTON_SOUTH);
  return open;
}

Program Window::program(std::span<const std::uint32_t> corners, std::span<const std::uint32_t> colours, const Drawn& how) {
  SDL_GPUShader* first = inside->half(corners, SDL_GPU_SHADERSTAGE_VERTEX, how.cornerTextures, how.cornerValues);
  SDL_GPUShader* second = inside->half(colours, SDL_GPU_SHADERSTAGE_FRAGMENT, how.colourTextures, how.colourValues);
  SDL_GPUColorTargetDescription target{};
  target.format = formatOf(how.dots);
  SDL_GPUGraphicsPipelineCreateInfo about{};
  about.vertex_shader = first;
  about.fragment_shader = second;
  about.primitive_type = how.corners == Drawn::Corners::Strip ? SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
  const SDL_GPUVertexBufferDescription whole{0, sizeof(Corner), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
  const SDL_GPUVertexAttribute parts[] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Corner, x)}, {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT2_NORM, offsetof(Corner, wayX)},
    {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Corner, u)}, {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, offsetof(Corner, more)},
    {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_USHORT2_NORM, offsetof(Corner, shadeX)}};
  if (how.corners == Drawn::Corners::Mesh) about.vertex_input_state = {&whole, 1, parts, 5};
  if (how.over != Drawn::Over::Replace) {
    const bool tint = how.over == Drawn::Over::Tint;
    SDL_GPUColorTargetBlendState& mix = target.blend_state;
    mix.enable_blend = true;
    mix.src_color_blendfactor = mix.src_alpha_blendfactor = tint ? SDL_GPU_BLENDFACTOR_ZERO : SDL_GPU_BLENDFACTOR_ONE;
    mix.dst_color_blendfactor = tint ? SDL_GPU_BLENDFACTOR_SRC_COLOR : how.over == Drawn::Over::Cover ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE; mix.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    mix.color_blend_op = mix.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
  }
  target.blend_state.enable_color_write_mask = how.blind;           // and then the mask is 0: nothing
  about.depth_stencil_state.enable_depth_test = how.hidden != Drawn::Hidden::Never;
  about.depth_stencil_state.enable_depth_write = how.hidden == Drawn::Hidden::Drawn;
  about.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;      // nearer is more, see Camera::view
  about.target_info.depth_stencil_format = formatOf(Dots::Depth);
  about.target_info.has_depth_stencil_target = how.depth;
  std::array<SDL_GPUColorTargetDescription, 4> targets;
  targets.fill(target);
  about.target_info.color_target_descriptions = targets.data();
  about.target_info.num_color_targets = how.colour ? static_cast<Uint32>(how.layers) : 0;
  about.multisample_state.sample_count = samplesOf(how.samples);
  about.rasterizer_state.enable_depth_clip = true;
  SDL_GPUGraphicsPipeline* made = SDL_CreateGPUGraphicsPipeline(inside->card, &about);
  SDL_ReleaseGPUShader(inside->card, first);
  SDL_ReleaseGPUShader(inside->card, second);
  if (!made) fail("The graphics card can't put a program together");
  inside->kept.programs.push_back(made);
  return {inside->kept.programs.size() - 1};
}

Mesh Window::mesh(std::span<const Corner> corners, std::span<const std::uint32_t> triangles) {
  Inside::Parcel one{};
  one.mesh = {corners.empty() ? nullptr : inside->buffer(SDL_GPU_BUFFERUSAGE_VERTEX, corners.size_bytes()), inside->buffer(SDL_GPU_BUFFERUSAGE_INDEX, triangles.size_bytes()), corners.size_bytes() + triangles.size_bytes()};
  inside->kept.meshes.push_back(one.mesh);
  inside->used += corners.size_bytes() + triangles.size_bytes();
  one.corners = static_cast<Uint32>(corners.size_bytes()); one.triangles = static_cast<Uint32>(triangles.size_bytes());
  one.from = corners.empty() ? inside->pack(triangles.data(), triangles.size_bytes(), nullptr, 0) : inside->pack(corners.data(), corners.size_bytes(), triangles.data(), triangles.size_bytes());
  inside->parcels.push_back(one);
  return {inside->kept.meshes.size() - 1};
}

static bool inBlocks(Dots dots) { return dots >= Dots::PressedScreen && dots <= Dots::PressedOne; }

/** How many bytes a picture takes, with its smaller copies. */
static std::size_t sizeOf(const TextureLook& look) {
  std::size_t all = 0;
  const int block = inBlocks(look.dots) ? 4 : 1;
  const auto part = [&](int side, int level) { return static_cast<std::size_t>((std::max(side >> level, 1) + block - 1) / block); };
  for (int level = 0; level < look.levels; level++) all += part(look.width, level) * part(look.height, level) * (look.form == Form::Solid ? static_cast<std::size_t>(std::max(look.layers >> level, 1)) : static_cast<std::size_t>(look.layers));
  return all * SDL_GPUTextureFormatTexelBlockSize(formatOf(look.dots)) * static_cast<std::size_t>(std::max(look.samples, 1));
}

Texture Window::texture(const TextureLook& wish) {
  TextureLook look = wish;
  if (!look.levels) for (int side = std::max({look.width, look.height, look.form == Form::Solid ? look.layers : 1}); side; side /= 2) look.levels++;
  SDL_GPUTextureCreateInfo about{};
  about.type = look.form == Form::Flat ? SDL_GPU_TEXTURETYPE_2D : look.form == Form::Layers ? SDL_GPU_TEXTURETYPE_2D_ARRAY : look.form == Form::Cubes ? SDL_GPU_TEXTURETYPE_CUBE_ARRAY : SDL_GPU_TEXTURETYPE_3D;
  about.format = formatOf(look.dots);
  about.usage = look.samples > 1 ? 0 : SDL_GPU_TEXTUREUSAGE_SAMPLER;
  if (look.dots == Dots::Depth) about.usage |= SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
  else if (look.drawn || (look.levels > 1 && !inBlocks(look.dots) && look.form != Form::Solid)) about.usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;        // smaller copies are drawn too
  about.width = static_cast<Uint32>(look.width); about.height = static_cast<Uint32>(look.height);
  about.layer_count_or_depth = static_cast<Uint32>(look.layers); about.num_levels = static_cast<Uint32>(look.levels);
  about.sample_count = samplesOf(look.samples);
  SDL_GPUTexture* made = SDL_CreateGPUTexture(inside->card, &about);
  if (!made) fail("The graphics card has no memory left for a picture");
  inside->kept.textures.push_back({made, look});
  inside->used += sizeOf(look);
  return {inside->kept.textures.size() - 1};
}

void Window::fill(Texture texture, const void* dots, std::size_t bytes, int layer, int level, bool smaller) {
  const Sheet& to = inside->kept.textures.at(texture.number);
  const auto part = [&](int side) { return static_cast<Uint32>(std::max(side >> level, 1)); };
  Inside::Parcel one{};
  one.texture = to.texture;
  one.wide = part(to.look.width); one.high = part(to.look.height); one.deep = to.look.form == Form::Solid ? part(to.look.layers) : 1;
  one.layer = static_cast<Uint32>(layer); one.level = static_cast<Uint32>(level); one.smaller = smaller && to.look.levels > 1;
  one.from = inside->pack(dots, bytes, nullptr, 0);
  inside->parcels.push_back(one);
}

TextureLook Window::about(Texture texture) const { return inside->kept.textures.at(texture.number).look; }
void Window::drop(Mesh mesh) {
  inside->sendParcels();                          // it may still be on its way
  Shape& one = inside->kept.meshes.at(mesh.number);
  SDL_ReleaseGPUBuffer(inside->card, one.corners); SDL_ReleaseGPUBuffer(inside->card, one.triangles);
  inside->used -= one.bytes;
  one = {};
}

void Window::drop(Texture texture) {
  inside->sendParcels();                          // it may still be on its way
  Sheet& one = inside->kept.textures.at(texture.number);
  SDL_ReleaseGPUTexture(inside->card, one.texture);
  one.texture = nullptr;
  inside->used -= sizeOf(one.look);
}

void Window::draw(const std::function<void(Frame&)>& paint, bool ahead) {
  inside->sendParcels();
  SDL_GPUCommandBuffer* work = SDL_AcquireGPUCommandBuffer(inside->card);
  if (!work) fail("The graphics card takes no work");

  SDL_GPUTexture* screen = nullptr;
  Uint32 width = 0, height = 0;
  if (inside->window && !SDL_WaitAndAcquireGPUSwapchainTexture(work, inside->window, &screen, &width, &height)) {
    SDL_CancelGPUCommandBuffer(work);
    fail("The window gives nothing to draw on");
  }
  if (inside->window && !screen) {                // out of sight: nothing to draw on and nothing to wait for
    SDL_Delay(10);
    if (!SDL_SubmitGPUCommandBuffer(work)) fail("The graphics card could not draw");
    return;
  }
  Working frame(inside->card, work, inside->kept, [this](const void* dots, std::size_t bytes) { return inside->pack(dots, bytes, nullptr, 0); });
  paint(frame);
  if (screen && frame.shown) {
    const Sheet& from = inside->kept.textures.at(frame.shown->number);
    SDL_GPUBlitInfo copy{};
    copy.source.texture = from.texture; copy.source.w = static_cast<Uint32>(from.look.width); copy.source.h = static_cast<Uint32>(from.look.height);
    copy.destination.texture = screen; copy.destination.w = width; copy.destination.h = height;
    copy.load_op = SDL_GPU_LOADOP_DONT_CARE;
    copy.filter = SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(work, &copy);
  }
  if (inside->window || ahead) { if (!SDL_SubmitGPUCommandBuffer(work)) fail("The graphics card could not draw"); return; }
  SDL_GPUFence* done = SDL_SubmitGPUCommandBufferAndAcquireFence(work);       // no screen to wait for: for the card then
  if (!done) fail("The graphics card could not draw");
  SDL_WaitForGPUFences(inside->card, true, &done, 1);
  SDL_ReleaseGPUFence(inside->card, done);
}

std::vector<std::uint8_t> Window::dots(Texture texture) { std::vector<std::uint8_t> all; dots(texture, all); return all; }

void Window::dots(Texture texture, std::vector<std::uint8_t>& all) {
  ask(texture);
  while (asked()) answer(all);
  if (inside->kept.textures.at(texture.number).look.dots == Dots::Window) for (std::size_t k = 0; k + 3 < all.size(); k += 4) std::swap(all[k], all[k + 2]);
}

void Window::ask(Texture texture) {
  if (inside->underway == inside->fetches.size()) throw std::runtime_error("Too many pictures were asked for: take the answers first");
  Inside::Fetch& one = inside->fetches[(inside->oldest + inside->underway) % inside->fetches.size()];
  const Sheet& from = inside->kept.textures.at(texture.number);
  const Uint32 wide = static_cast<Uint32>(from.look.width), high = static_cast<Uint32>(from.look.height), bytes = wide * high * 4;
  if (one.room < bytes) {
    if (one.into) SDL_ReleaseGPUTransferBuffer(inside->card, one.into);
    const SDL_GPUTransferBufferCreateInfo about{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes, 0};
    one.into = SDL_CreateGPUTransferBuffer(inside->card, &about);
    one.room = one.into ? bytes : 0;
  }
  SDL_GPUCommandBuffer* work = one.into ? SDL_AcquireGPUCommandBuffer(inside->card) : nullptr;
  if (!work) fail("The picture can't be fetched from the graphics card");
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(work);
  SDL_GPUTextureRegion part{};
  part.texture = from.texture; part.w = wide; part.h = high; part.d = 1;
  const SDL_GPUTextureTransferInfo to{one.into, 0, wide, high};
  SDL_DownloadFromGPUTexture(pass, &part, &to);
  SDL_EndGPUCopyPass(pass);
  one.done = SDL_SubmitGPUCommandBufferAndAcquireFence(work);
  if (!one.done) fail("The picture can't be fetched from the graphics card");
  one.bytes = bytes;
  inside->underway++;
}

int Window::asked() const { return static_cast<int>(inside->underway); }

bool Window::answer(std::vector<std::uint8_t>& all) {
  if (!inside->underway) throw std::runtime_error("No picture was asked for");
  Inside::Fetch& one = inside->fetches[inside->oldest];
  const bool waited = !SDL_QueryGPUFence(inside->card, one.done);
  SDL_WaitForGPUFences(inside->card, true, &one.done, 1);
  SDL_ReleaseGPUFence(inside->card, one.done);
  one.done = nullptr;
  inside->oldest = (inside->oldest + 1) % inside->fetches.size(); inside->underway--;
  all.resize(one.bytes);
  if (const void* there = SDL_MapGPUTransferBuffer(inside->card, one.into, false)) SDL_memcpy(all.data(), there, one.bytes); else fail("The picture can't be fetched from the graphics card");
  SDL_UnmapGPUTransferBuffer(inside->card, one.into);
  return waited;
}

bool Window::pressed() const {
  return SDL_GPUTextureSupportsFormat(inside->card, SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER);
}

std::size_t Window::memory() const { return inside->used; }

std::string Window::graphics() const {
  const char* name = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(inside->card), SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown card");
  return std::string(SDL_GetGPUDeviceDriver(inside->card)) + " on " + name;
}

}  // namespace engine
