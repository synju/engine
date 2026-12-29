#include "engine/solid.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCylinderShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace engine {

namespace {

constexpr JPH::ObjectLayer STILL = 0, MOVES = 1;
constexpr std::uint64_t ROOM = ~std::uint64_t{0};
constexpr JPH::uint THINGS = 512;

JPH::Vec3 to(Vec3 v) { return {v.x, v.y, v.z}; }
Vec3 from(JPH::Vec3Arg v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
JPH::Quat to(const Turn& r) {
  return JPH::Mat44(JPH::Vec4(r[0], r[3], r[6], 0), JPH::Vec4(r[1], r[4], r[7], 0), JPH::Vec4(r[2], r[5], r[8], 0), JPH::Vec4(0, 0, 0, 1)).GetQuaternion().Normalized();
}
Turn from(JPH::QuatArg q) {
  const JPH::Mat44 m = JPH::Mat44::sRotation(q);
  Turn r;
  for (JPH::uint a = 0; a < 3; a++) for (JPH::uint b = 0; b < 3; b++) r[a * 3 + b] = m(a, b);
  return r;
}

struct Layers final : JPH::BroadPhaseLayerInterface {
  JPH::uint GetNumBroadPhaseLayers() const override { return 2; }
  JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer one) const override { return JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(one)); }
};
struct AgainstLayer final : JPH::ObjectVsBroadPhaseLayerFilter {
  bool ShouldCollide(JPH::ObjectLayer one, JPH::BroadPhaseLayer other) const override { return one == MOVES || other == JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(MOVES)); }
};
struct Against final : JPH::ObjectLayerPairFilter {
  bool ShouldCollide(JPH::ObjectLayer one, JPH::ObjectLayer other) const override { return one == MOVES || other == MOVES; }
};

/** Remembers what touched. It is called from inside a step, in which nothing may be changed. */
struct Listener final : JPH::ContactListener {
  std::vector<Touching>* all = nullptr;
  void met(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where) const {
    const bool turned = a.GetUserData() == ROOM;
    const JPH::Body& one = turned ? b : a; const JPH::Body& other = turned ? a : b;
    JPH::RVec3 at = JPH::RVec3::sZero();
    for (JPH::uint k = 0; k < where.mRelativeContactPointsOn1.size(); k++) at += where.GetWorldSpaceContactPointOn1(k);
    at /= static_cast<float>(where.mRelativeContactPointsOn1.size());
    const JPH::Vec3 way = turned ? where.mWorldSpaceNormal : -where.mWorldSpaceNormal, speed = one.GetPointVelocity(at) - other.GetPointVelocity(at);
    const float into_ = -speed.Dot(way);
    const int ball = static_cast<int>(one.GetShape()->GetSubShapeUserData(turned ? where.mSubShapeID2 : where.mSubShapeID1));
    all->push_back({static_cast<int>(one.GetUserData()), other.GetUserData() == ROOM ? -1 : static_cast<int>(other.GetUserData()), ball, from(at), from(way), into_, (speed + way * into_).Length()});
  }
  void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where, JPH::ContactSettings&) override { met(a, b, where); }
  void OnContactPersisted(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where, JPH::ContactSettings&) override { met(a, b, where); }
};

/** Jolt's own tables, once for the whole program. */
void begin() {
  static const bool done = [] {
    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory;
    JPH::RegisterTypes();
    return true;
  }();
  static_cast<void>(done);
}

JPH::Ref<JPH::Shape> made(const JPH::ShapeSettings& settings, const std::string& what) {
  const JPH::ShapeSettings::ShapeResult result = settings.Create();
  if (result.HasError()) throw std::runtime_error("The shape of " + what + " can't be touched: " + result.GetError().c_str());
  return result.Get();
}

constexpr float CLOSE = 4, REACH = 14;            // m around what moves: what is needed at once, and what is made at all

/** Around its middle, whatever Jolt takes for that. */
JPH::Ref<JPH::Shape> shapeOf(const Feel& form) {
  JPH::Ref<JPH::Shape> shape;
  if (form.balls.size() == 1 && length(form.balls[0].at) < 1e-6f) shape = new JPH::SphereShape(form.balls[0].radius);
  else if (!form.balls.empty()) {
    JPH::StaticCompoundShapeSettings all;
    for (std::size_t k = 0; k < form.balls.size(); k++) {
      const JPH::Ref<JPH::Shape> ball = new JPH::SphereShape(form.balls[k].radius);
      ball->SetUserData(k);
      all.AddShape(to(form.balls[k].at), JPH::Quat::sIdentity(), ball);
    }
    shape = made(all, "something that moves");
  } else if (form.high > 0) {
    const float thin = std::min({form.start, form.end, form.high / 2}) * 0.1f;
    const JPH::Ref<JPH::Shape> round = made(JPH::TaperedCylinderShapeSettings(form.high / 2, form.end, form.start, std::min(thin, 0.002f)), "something round");
    shape = made(JPH::RotatedTranslatedShapeSettings(JPH::Vec3::sZero(), JPH::Quat::sFromTo(JPH::Vec3::sAxisY(), to(unit(form.axis))), round), "something round");
  } else {
    const JPH::Vec3 half = JPH::Vec3::sMax(to(form.half), JPH::Vec3::sReplicate(0.0008f));
    shape = new JPH::BoxShape(half, std::min(half.ReduceMin() * 0.5f, 0.001f));
  }
  if (shape->GetCenterOfMass().LengthSq() < 1e-14f) return shape;
  return made(JPH::OffsetCenterOfMassShapeSettings(-shape->GetCenterOfMass(), shape), "something that moves");
}

}  // namespace

struct Solid::Inside {
  explicit Inside(const StoredRoom& room_) : room(room_), state(room_.pieces.size(), 0) {}
  ~Inside() {
    { const std::lock_guard held(lock); stop = true; }
    news.notify_all();
    for (std::thread& one : workers) one.join();
  }

  /** Reads and builds pieces, whichever is nearest. helps: only while what is close by is missing, or it would take the time that drawing needs. */
  void work(bool helps) {
    try {
      File file(room.points);
      for (;;) {
        std::size_t best = 0;
        {
          std::unique_lock held(lock);
          for (;;) {
            if (stop) return;
            float least = 1e9f;
            for (std::size_t k = 0; k < state.size(); k++) if (!state[k]) if (const float far = away(room.pieces[k]); far < least) { least = far; best = k; }
            if (least == 1e9f) return;            // all of them are done, or being done
            if (least < (helps ? CLOSE : REACH)) break;
            news.wait(held);
          }
          state[best] = 1;
        }
        const StoredRoom::Chunk chunk = room.load(file, best, 0, true);
        JPH::Ref<JPH::Shape> shape;
        if (!chunk.triangles.empty()) {
          JPH::VertexList corners; JPH::IndexedTriangleList faces;
          corners.reserve(chunk.corners.size()); faces.reserve(chunk.triangles.size() / 3);
          for (const Corner& one : chunk.corners) corners.push_back({one.x, one.y, one.z});
          for (std::size_t k = 0; k + 2 < chunk.triangles.size(); k += 3) faces.push_back({chunk.triangles[k], chunk.triangles[k + 1], chunk.triangles[k + 2], 0, chunk.numbers[chunk.triangles[k]]});
          JPH::MeshShapeSettings settings(std::move(corners), std::move(faces));
          settings.mPerTriangleUserData = true;
          settings.mBuildQuality = JPH::MeshShapeSettings::EBuildQuality::FavorBuildSpeed;
          if (!settings.mIndexedTriangles.empty()) shape = made(settings, "the room");
        }
        const std::lock_guard held(lock);
        built.emplace_back(best, shape);
      }
    } catch (...) {
      const std::lock_guard held(lock);
      problem = std::current_exception();
    }
  }
  float away(const Box& box) const {
    const Vec3 off{std::max({box.low.x - middle.x, middle.x - box.high.x, 0.0f}), std::max({box.low.y - middle.y, middle.y - box.high.y, 0.0f}), std::max({box.low.z - middle.z, middle.z - box.high.z, 0.0f})};
    return length(off);
  }

  /** What was built becomes part of the world. */
  void take(Vec3 at) {
    std::vector<std::pair<std::size_t, JPH::Ref<JPH::Shape>>> now;
    {
      const std::lock_guard held(lock);
      if (problem) std::rethrow_exception(problem);
      now.swap(built);
      if (length(at - middle) > 0.25f) { middle = at; news.notify_all(); }
    }
    for (const auto& [piece, shape] : now) {
      if (shape) {
        JPH::BodyCreationSettings body(shape, JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, STILL);
        body.mFriction = 1; body.mUserData = ROOM;
        world.GetBodyInterface().CreateAndAddBody(body, JPH::EActivation::DontActivate);
      }
      const std::lock_guard held(lock);
      state[piece] = 2;
      there++;
    }
    if (!now.empty() && there == state.size()) world.OptimizeBroadPhase();
  }

  const StoredRoom& room;
  mutable std::mutex lock;                        // for all up to `built`
  std::condition_variable news;
  bool stop = false;
  Vec3 middle;
  std::vector<char> state;                        // of each piece: 0 waiting, 1 being built, 2 there
  std::exception_ptr problem;
  std::vector<std::pair<std::size_t, JPH::Ref<JPH::Shape>>> built;

  std::size_t there = 0;
  std::vector<std::thread> workers;
  Layers layers; AgainstLayer againstLayer; Against against; Listener listener;
  std::unique_ptr<JPH::TempAllocatorImpl> scratch;
  std::unique_ptr<JPH::JobSystemSingleThreaded> jobs;
  JPH::PhysicsSystem world;
  std::vector<JPH::BodyID> things;
  std::vector<Touching> touching;
};

Solid::Solid(const StoredRoom& room) {
  begin();
  inside = std::make_unique<Inside>(room);
  Inside& in = *inside;
  in.middle = room.eye;
  in.scratch = std::make_unique<JPH::TempAllocatorImpl>(16 << 20);
  in.jobs = std::make_unique<JPH::JobSystemSingleThreaded>(JPH::cMaxPhysicsJobs);
  in.world.Init(static_cast<JPH::uint>(room.pieces.size()) + THINGS, 0, 8192, 4096, in.layers, in.againstLayer, in.against);
  in.world.SetGravity({0, 0, -9.81f});
  JPH::PhysicsSettings settings;
  settings.mSpeculativeContactDistance = 0.001f; settings.mPenetrationSlop = 0.0002f; settings.mMaxPenetrationDistance = 0.02f; settings.mManifoldTolerance = 0.0002f;
  settings.mBodyPairCacheMaxDeltaPositionSq = 1e-8f; settings.mContactPointPreserveLambdaMaxDistSq = 1e-6f;
  settings.mMinVelocityForRestitution = 0.25f; settings.mPointVelocitySleepThreshold = 0.02f; settings.mTimeBeforeSleep = 0.35f;
  in.world.SetPhysicsSettings(settings);
  in.listener.all = &in.touching;
  in.world.SetContactListener(&in.listener);
  const unsigned many = std::clamp(std::thread::hardware_concurrency() / 4, 1u, 4u);
  for (unsigned k = 0; k < many; k++) in.workers.emplace_back([&in, k] { in.work(k > 0); });
}
Solid::~Solid() = default;

void Solid::want(Vec3 at) {
  inside->take(at);
}

bool Solid::ready(Vec3 at, float reach) const {
  const std::lock_guard held(inside->lock);
  for (std::size_t k = 0; k < inside->state.size(); k++) if (inside->state[k] < 2 && holds(inside->room.pieces[k], at, reach)) return false;
  return true;
}

float Solid::reach(Vec3 start, Vec3 way, float limit, int without) const {
  const JPH::RRayCast cast{to(start), to(way * limit)};
  JPH::RayCastResult hit;
  const JPH::IgnoreSingleBodyFilter others(inside->things.at(static_cast<std::size_t>(without)));
  return inside->world.GetNarrowPhaseQuery().CastRay(cast, hit, {}, {}, others) ? hit.mFraction * limit : limit;
}

std::optional<Solid::Met> Solid::ray(Vec3 start, Vec3 way, float limit) const {
  const JPH::RRayCast cast{to(start), to(way * limit)};
  JPH::RayCastResult hit;
  const JPH::SpecifiedBroadPhaseLayerFilter layer(JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(STILL)));
  if (!inside->world.GetNarrowPhaseQuery().CastRay(cast, hit, layer)) return std::nullopt;
  Met met{hit.mFraction * limit, 0};
  const JPH::BodyLockRead body(inside->world.GetBodyLockInterface(), hit.mBodyID);
  if (body.Succeeded()) met.point = static_cast<const JPH::MeshShape*>(body.GetBody().GetShape())->GetTriangleUserData(hit.mSubShapeID2);
  return met;
}

int Solid::add(const Feel& form, Vec3 at, const Turn& turn) {
  if (inside->things.size() == THINGS) throw std::runtime_error("there are more moving things than the engine can keep");
  JPH::BodyCreationSettings body(shapeOf(form), to(at), to(turn), JPH::EMotionType::Dynamic, MOVES);
  body.mUserData = inside->things.size();
  body.mFriction = form.grip * form.grip; body.mRestitution = form.spring;          // Jolt takes the root of both sides' product, the room's is 1
  body.mLinearDamping = 0; body.mAngularDamping = form.rolls;
  body.mMotionQuality = JPH::EMotionQuality::LinearCast; body.mApplyGyroscopicForce = true;
  body.mMaxLinearVelocity = 30; body.mMaxAngularVelocity = 80;
  body.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
  body.mMassPropertiesOverride.mMass = form.kg;
  body.mMassPropertiesOverride.mInertia = JPH::Mat44::sScale(to(form.turns));
  const JPH::BodyID made_ = inside->world.GetBodyInterface().CreateAndAddBody(body, JPH::EActivation::DontActivate);
  if (made_.IsInvalid()) throw std::runtime_error("there are more things than the engine can keep solid");
  inside->things.push_back(made_);
  return static_cast<int>(inside->things.size()) - 1;
}

Moving Solid::where(int thing) const {
  const JPH::BodyInterface& bodies = inside->world.GetBodyInterface();
  const JPH::BodyID id = inside->things.at(static_cast<std::size_t>(thing));
  JPH::Vec3 speed, spin; JPH::RVec3 at; JPH::Quat turn;
  bodies.GetPositionAndRotation(id, at, turn); bodies.GetLinearAndAngularVelocity(id, speed, spin);
  return {from(at), from(speed), from(spin), from(turn), bodies.IsActive(id)};
}

void Solid::put(int thing, const Moving& now) {
  JPH::BodyInterface& bodies = inside->world.GetBodyInterface();
  const JPH::BodyID id = inside->things.at(static_cast<std::size_t>(thing));
  bodies.SetPositionRotationAndVelocity(id, to(now.at), to(now.turn), to(now.speed), to(now.spin));
  if (now.awake) bodies.ActivateBody(id); else bodies.DeactivateBody(id);
}

void Solid::push(int thing, Vec3 force, Vec3 twist) {
  inside->world.GetBodyInterface().AddForceAndTorque(inside->things.at(static_cast<std::size_t>(thing)), to(force), to(twist), JPH::EActivation::DontActivate);
}

void Solid::knock(int thing, Vec3 at, Vec3 press) {
  inside->world.GetBodyInterface().AddImpulse(inside->things.at(static_cast<std::size_t>(thing)), to(press), to(at));
}

void Solid::wake(int thing) {
  JPH::BodyInterface& bodies = inside->world.GetBodyInterface();
  const JPH::BodyID id = inside->things.at(static_cast<std::size_t>(thing));
  bodies.ActivateBody(id); bodies.ResetSleepTimer(id);
}

void Solid::step(float seconds) {
  inside->touching.clear();
  inside->world.Update(seconds, 1, inside->scratch.get(), inside->jobs.get());
}

const std::vector<Touching>& Solid::touching() const { return inside->touching; }

}  // namespace engine
