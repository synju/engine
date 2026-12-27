#include "engine/daylight.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace engine {

namespace {

constexpr float PI = 3.14159265f;
constexpr float LUMENS = BRIGHT;                     // lux for each unit of light, see lights.js of drone-nn
constexpr float FADING = 3.2f;                    // s from one time of day to another
constexpr float FULL_SIGHT = 30, DARKER = 0.13f;  // lux from which a room looks as bright as any; how much darker it looks per halving below
constexpr float NIGHTLY = 0.3f;                   // how bright a night looks outside, beside one in a lit room
constexpr float MOONLIT = -0.4f;                  // under an open sky there is always something to see: this many halvings darker, at most
constexpr float GLIMPSE = 5;                      // from a dark room it never looks more times brighter outside than once one is there
constexpr float STILL_SEEN = 0.15f, STILL_OUT = 0.25f;    // beside such a light eyes still make out this much of a dark room, and of a night outside
constexpr float WITHIN = 2, BEYOND = 3;           // how many times brighter than the rooms it looks outside, seen from inside and from outside, at most

const std::map<Weather, Air> AIRS = {
  {Weather::Clear, {}},
  {Weather::Clouds, {.cover = 1, .dark = 0.12f, .fog = 0.002f, .high = 30, .share = 1, .sun = 0.25f}},
  {Weather::LightDrizzle, {.cover = 1, .dark = 0.2f, .rain = 0.08f, .wet = 0.45f, .fog = 0.003f, .high = 30, .share = 0.95f, .sun = 0.2f}},
  {Weather::Drizzle, {.cover = 1, .dark = 0.28f, .rain = 0.18f, .wet = 0.65f, .fog = 0.004f, .high = 30, .share = 0.88f, .sun = 0.17f}},
  {Weather::LightRain, {.cover = 1, .dark = 0.36f, .rain = 0.32f, .wet = 0.85f, .fog = 0.0045f, .high = 30, .share = 0.8f, .sun = 0.13f}},
  {Weather::Rain, {.cover = 1, .dark = 0.45f, .rain = 0.5f, .wet = 1, .fog = 0.005f, .high = 30, .share = 0.7f, .sun = 0.1f}},
  {Weather::HeavyRain, {.cover = 1, .dark = 0.55f, .rain = 0.75f, .wet = 1, .fog = 0.012f, .high = 30, .share = 0.6f, .sun = 0.06f}},
  {Weather::InsaneRain, {.cover = 1, .dark = 0.65f, .rain = 1, .wet = 1, .fog = 0.028f, .high = 30, .share = 0.5f, .sun = 0.03f}},
  {Weather::Fog, {.cover = 1, .dark = 0.1f, .wet = 0.3f, .fog = 0.075f, .high = 9, .share = 0.85f, .sun = 0.03f}},
  {Weather::Banks, {.cover = 0.6f, .dark = 0.05f, .wet = 0.35f, .fog = 0.012f, .high = 12, .banks = 1, .share = 0.95f, .sun = 0.3f}},
};

float lum(Vec3 c) { return 0.21f * c.x + 0.72f * c.y + 0.07f * c.z; }
float mix(float a, float b, float part) { return a * (1 - part) + b * part; }
Vec3 over(Vec3 a, Vec3 b) { return {a.x / std::max(b.x, 1e-9f), a.y / std::max(b.y, 1e-9f), a.z / std::max(b.z, 1e-9f)}; }
float log2At(float v) { return std::log2(std::max(v, 1e-9f)); }

}  // namespace

Daylight::Daylight(const StoredRoom& room_) : room(room_), wished(room_.condition), dice(static_cast<unsigned>(room_.seed)) {
  if (std::none_of(room.times.begin(), room.times.end(), [&](const Time& one) { return one.name == wished; })) wished = room.times.front().name;
  moment = momentOf(wished, sky);
  lampPart = moment.lit ? 1 : 0;
  tell();
}

void Daylight::take(std::vector<StoredRoom::Sample> samples_) {
  if (samples.empty()) entered = false;           // until now it was a guess: nothing to get used to slowly
  samples = std::move(samples_);
  measure(moment);
  if (from) { measure(*from); measure(*to); measure(after); }
}

Daylight::Moment Daylight::momentOf(const std::string& name, Weather weather) const {
  const auto found = std::find_if(room.times.begin(), room.times.end(), [&](const Time& one) { return one.name == name; });
  if (found == room.times.end()) throw std::runtime_error("this room has no time of day called " + name);
  Moment made;
  static_cast<Time&>(made) = *found;
  made.lampOut = made.dark ? 1 : 0;
  made.night = name == "moonlight" ? 1.5f / LUMENS : name == "street-light" ? 30 / LUMENS : 1;        // Blender worked these out for far more light
  weathered(made, weather);
  made.ratio = over(made.sky, made.day[0]);
  measure(made);
  return made;
}

void Daylight::weathered(Moment& time, Weather weather) const {
  time.air = AIRS.at(weather);
  Air& air = time.air;
  if (time.name == "overcast") air.cover = 1;
  if (weather == Weather::Clear) return;
  const auto overcast = std::find_if(room.times.begin(), room.times.end(), [](const Time& one) { return one.name == "overcast"; });
  const float share = time.name == "morning" ? 0.75f : time.name == "midday" ? 1 : time.name == "sunset" ? 0.35f : 0;       // how much light an overcast day gives at other times
  const std::size_t suns = static_cast<std::size_t>(room.suns);
  if (share > 0 && overcast != room.times.end()) {                        // by day: the light of an overcast one
    const float now = share * air.share, much = air.cover * (weather == Weather::Banks ? 0.7f : 1);
    const auto mixed = [&](Vec3 a, Vec3 b) { return a * (1 - much) + b * (now * much); };
    time.day[0] = mixed(time.day[0], overcast->day[0]);
    for (std::size_t k = 1; k <= suns; k++) time.day[k] = time.day[k] * air.sun;
    time.sky = mixed(time.sky, overcast->sky); time.tint = mixed(time.tint, overcast->tint);
    time.sun = time.sun * air.sun; time.soft = std::max(time.soft, 0.025f);
    time.exposure = std::min(time.exposure * (1 - much) + (overcast->exposure - std::log2(now)) * much, time.exposure + 1.2f);
  } else if (time.name != "overcast") {           // at night, and when it gets dark
    const float moon = time.name == "moonlight" ? 0.35f : 1;
    time.day[0] = time.day[0] * 0.85f;
    for (std::size_t k = 1; k <= suns; k++) time.day[k] = time.day[k] * moon;
    time.sky = time.sky * 0.85f; time.tint = time.tint * 0.85f; time.sun = time.sun * moon;
    if (moon < 1) time.exposure += 0.7f;
  } else {
    time.day[0] = time.day[0] * air.share;
    for (std::size_t k = 1; k <= suns; k++) time.day[k] = time.day[k] * (air.sun * 3);
    time.sky = time.sky * air.share; time.tint = time.tint * air.share; time.sun = time.sun * (air.sun * 3); time.exposure -= std::log2(air.share);
  }
  time.exposure -= 0.7f * air.dark;               // a dark day looks dark
}

/** What most of the rooms gets, from outside and of their lamps; and the same of the garage, the shed and the yard, there
 *  before it is made as strong as it really is outside. */
void Daylight::measure(Moment& time) const {
  time.usual.assign(room.zones.size() + 1, {time.looks / 0.3f / std::exp2(time.exposure), 0});         // a guess: as it should look
  time.bright = time.sunny ? 0.35f * lum(time.sun) * std::max(-time.sunWay.z, 0.0f) / PI : 0;
  if (samples.empty()) return;
  std::vector<std::array<std::vector<float>, 2>> own(room.zones.size() + 1);
  for (const StoredRoom::Sample& one : samples) {
    Vec3 day, lamp;
    for (std::size_t k = 0; k < CHANNELS; k++) { day = day + one.light[k] * time.day[k]; lamp = lamp + one.light[k] * time.bulbs[k]; }
    if (one.zone >= 0) { day = day * time.ratio; lamp = lamp * time.lampOut; }
    auto& list = own[static_cast<std::size_t>(one.zone + 1)];
    list[0].push_back(lum(day)); list[1].push_back(lum(lamp));
  }
  for (std::size_t k = 0; k < own.size(); k++) for (std::size_t i = 0; i < 2; i++) {
    std::vector<float>& list = own[k][i];
    const std::size_t at = static_cast<std::size_t>(static_cast<float>(list.size()) * 0.55f);
    if (!list.empty()) std::nth_element(list.begin(), list.begin() + static_cast<std::ptrdiff_t>(at), list.end());
    time.usual[k][i] = std::max(list.empty() ? 0 : list[at], 1e-6f);
  }
}

/** This time as it is drawn just now, flickering lamps, eyes and all, to fade from or to. */
Daylight::Moment Daylight::frozen() const {
  Moment now = moment;
  const Parts much = parts();
  for (std::size_t k = 0; k < CHANNELS; k++) { now.day[k] = now.day[k] * much.day; now.bulbs[k] = now.bulbs[k] * much.lamp; }
  now.sky = now.sky * much.day; now.tint = now.tint * much.day; now.sun = now.sun * much.sun; now.bright *= much.sun;
  for (auto& one : now.usual) { one[0] *= much.day; one[1] *= much.lamp; }
  now.exposure += stops; now.outer = outerNow();
  return now;
}

/** Part way from one to the other: as if one picture faded into the other. But the sun first goes, then comes, as it has one place at a time. */
Daylight::Moment Daylight::between(const Moment& a, const Moment& b, float part) {
  Moment now = b;
  now.exposure = mix(a.exposure, b.exposure, part);
  const float p = (1 - part) * std::exp2(a.exposure - now.exposure), q = part * std::exp2(b.exposure - now.exposure);
  now.outer = std::exp(mix(std::log(a.outer), std::log(b.outer), part));
  const auto within = [&](Vec3 x, Vec3 y) { return x * p + y * q; };
  const auto outside = [&](Vec3 x, Vec3 y) { return (x * (p * a.outer) + y * (q * b.outer)) * (1 / now.outer); };
  for (std::size_t k = 0; k < CHANNELS; k++) { now.day[k] = within(a.day[k], b.day[k]); now.bulbs[k] = within(a.bulbs[k], b.bulbs[k]); }
  now.sky = outside(a.sky, b.sky); now.tint = outside(a.tint, b.tint); now.ratio = over(now.sky, now.day[0]);
  now.lampOut = mix(a.lampOut, b.lampOut, part);
  const Vec3 off = a.sunWay - b.sunWay;
  const bool late = part >= 0.5f, alike = a.sunny && b.sunny && dot(off, off) < 1e-9f;
  const float shineA = alike ? p : late ? 0 : p * (1 - 2 * part), shineB = alike ? q : late ? q * (2 * part - 1) : 0;
  const Moment& one = late ? b : a;
  now.sunny = one.sunny; now.sunWay = one.sunWay; now.soft = one.soft;
  now.sun = a.sun * shineA + b.sun * shineB; now.bright = a.bright * shineA + b.bright * shineB;
  now.looks = std::exp(mix(std::log(a.looks), std::log(b.looks), part));
  now.lit = true; now.night = 1;
  now.usual[0] = {a.usual[0][0] * p + b.usual[0][0] * q, a.usual[0][1] * p + b.usual[0][1] * q};
  for (std::size_t k = 1; k < now.usual.size(); k++) now.usual[k] = {(a.usual[k][0] * p * a.outer + b.usual[k][0] * q * b.outer) / now.outer, a.usual[k][1] * p + b.usual[k][1] * q};
  const auto air = [&](float Air::*what) { now.air.*what = mix(a.air.*what, b.air.*what, part); };
  for (float Air::*what : {&Air::cover, &Air::dark, &Air::rain, &Air::wet, &Air::fog, &Air::high, &Air::banks, &Air::share, &Air::sun}) air(what);
  return now;
}

void Daylight::turnTo(const std::string& time, Weather weather) {
  if (time == wished && weather == sky) return;
  Moment next = momentOf(time, weather);
  wished = time; sky = weather;
  fadeTo(std::move(next));
}

void Daylight::anew() { fadeTo(momentOf(wished, sky)); }

void Daylight::fadeTo(Moment next) {
  const Moment was = frozen();
  // What it will be like once it is there, eyes and all.
  const Moment had = moment; const float hadStops = stops, hadLamp = lampPart;
  from.reset(); moment = next;
  if (kind == Lamps::Steady) lampPart = next.lit ? 1 : 0;
  stepEyes(0);
  to = frozen(); after = next; stopsAfter = stops;
  moment = had; stops = hadStops;
  if (kind != Lamps::Steady) lampPart = hadLamp;
  from = was; part = 0;
}

void Daylight::lamps(Lamps kind_, bool evening) {
  kind = kind_;
  const auto evenly = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(dice); };
  const auto upTo = [&](float a, float b) { return a * std::pow(b / a, evenly(0, 1)); };
  dayPart = 1; lampPart = moment.lit ? 1 : 0; flash = left = peak = 0; strokes = 0;
  turned = evenly(0, 1); period = upTo(4, 20); low = 0.1f * evenly(0, 1);
  const float usually = std::max(moment.usual[0][0] * PI * LUMENS, 1.0f);
  const auto outside = [&](float a, float b) { dayPart = std::min(1.0f, upTo(a, b) / (moment.night * usually)); };
  if (kind == Lamps::Dark || kind == Lamps::Storm) { outside(0.01f, 3); lampPart = 0; left = 0.3f * upTo(2, 10); }
  else if (kind != Lamps::Steady && evening) outside(0.3f, 60);
  if (kind == Lamps::Dim) lampPart = upTo(0.03f, 0.3f);
}

/** How the lamps change. All figures are estimates, explained in room_light.py of drone-nn. */
void Daylight::stepLamps(float seconds) {
  const auto evenly = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(dice); };
  const auto nowAndThen = [&](float mean) { return -mean * std::log(1 - evenly(0, 0.9999f)); };
  left -= seconds;
  if (kind == Lamps::Fade) {
    turned = std::fmod(turned + seconds / period, 1.0f);
    lampPart = low + (1 - low) * std::pow(0.5f + 0.5f * std::cos(2 * PI * turned), 1.5f);
  } else if (kind == Lamps::Flicker && left <= 0) {
    if (lampPart >= 1) { lampPart = 0.35f * evenly(0, 1); left = nowAndThen(0.07f); }
    else { lampPart = 1; left = nowAndThen(evenly(0, 1) < 0.65f ? 0.08f : 1.5f); }         // a few times in a row, then it holds for a while
  } else if (kind == Lamps::Storm) {
    const float usually = std::max(moment.usual[0][0] * PI * LUMENS, 1.0f);
    flash *= std::exp(-seconds / 0.06f);
    if (flash * usually < 0.01f) flash = 0;
    if (left <= 0) {
      if (!strokes) { strokes = 1 + static_cast<int>(4 * evenly(0, 0.999f)); peak = 20 * std::pow(20.0f, evenly(0, 1)); }          // a new flash, of a few strokes
      strokes--;
      flash = std::max(flash, peak * evenly(0.4f, 1) / usually);
      left = strokes ? evenly(0.04f, 0.15f) : 2 * std::pow(5.0f, evenly(0, 1));
    }
  }
}

/** How much light there really is now from outside, of the sun and of the lamps. */
Daylight::Parts Daylight::parts() const {
  if (from) return {};                            // that is in the numbers already, see frozen
  const float usual = dayPart * moment.night;
  return {usual + flash, usual, lampPart};
}

int Daylight::zoneAt(Vec3 p) const {
  const int last = static_cast<int>(room.zones.size()) - 1;
  for (int k = room.areas; k < last; k++) if (holds(room.zones[static_cast<std::size_t>(k)].box, p)) return k;
  if (const float in = room.inVoid(p); in > 0) return in > 0.12f ? last : -1;
  for (int k = 0; k < last; k++) { const Box& box = room.zones[static_cast<std::size_t>(k)].box; if (p.x > box.low.x && p.x < box.high.x && p.y > box.low.y && p.y < box.high.y && p.z < box.high.z) return k; }
  return std::abs(p.x) > room.size.x / 2 + 0.12f || std::abs(p.y) > room.size.y / 2 + 0.12f || p.z > room.size.z ? last : -1;
}

/** How bright things are there on average, as three numbers to go with those of parts(). outer: how many times stronger it is outside. */
std::array<float, 3> Daylight::usualAt(int at, float outer) const {
  if (at < room.areas) return {moment.usual[0][0], 0, moment.usual[0][1]};
  const auto& one = moment.usual[static_cast<std::size_t>(at) + 1];
  return {one[0] * outer, at + 1 == static_cast<int>(room.zones.size()) ? moment.bright * outer : 0, one[1]};
}

/** How bright light on things has to be to look as it should at this time of day. */
float Daylight::wellLit() const { return moment.looks / 0.3f / std::exp2(moment.exposure); }

/** How many times stronger the light outside is drawn. Really it is more; eyes, unlike cameras, even it out. */
float Daylight::outerNow() const {
  if (from) return moment.outer;
  const Parts now = parts();
  const auto yard = usualAt(static_cast<int>(room.zones.size()) - 1, 1);
  const float inside = moment.usual[0][0] * now.day + moment.usual[0][1] * now.lamp, outside = std::max(yard[0] * now.day + yard[1] * now.sun, 1e-9f);
  const auto most = [&](float light_) { return std::log(std::min(moment.outer, std::max(1.0f, light_ / outside))); };
  return std::exp(mix(most(WITHIN * inside), most(BEYOND * std::max(inside, wellLit())), out));
}

/** Eyes get used to less light, but slowly and not wholly: in the dark there are only faint shapes. */
void Daylight::stepEyes(float seconds) {
  const auto ease = [&](float speed) { return seconds > 0 ? 1 - std::exp(-seconds * speed) : 1; };
  const bool outside = zone >= room.areas;
  out += ((outside ? 1.0f : 0.0f) - out) * ease(2.5f);
  const Parts now = parts();
  const float outer = outerNow();
  const auto sum = [&](const std::array<float, 3>& one) { return one[0] * now.day + one[1] * now.sun + one[2] * now.lamp; };
  const auto here = usualAt(zone, outer);
  const float own = sum(here), yard = outside ? sum(usualAt(static_cast<int>(room.zones.size()) - 1, outer)) : 0;        // seen out of a garage: eyes settle between the two, and never so far that the yard turns white
  const float glimpse = outside ? sum(usualAt(0, 1)) / 8 : 0;             // lit windows in the dark are not to dazzle
  const float all = std::max(std::max({own, std::pow(own, 0.68f) * std::pow(yard, 0.32f), yard / 5, glimpse}) * PI * LUMENS + extra + fires, 1e-4f), lux = std::max(all - here[0] * flash * PI * LUMENS, 1e-4f);
  const bool night = moment.looks < 0.06f;
  const float likeOut = wellLit() * (night ? NIGHTLY : 1) * PI * LUMENS;
  const float like = outside ? likeOut : (moment.usual[0][0] + (moment.lit ? moment.usual[0][1] : 0)) * PI * LUMENS;
  const auto dimmer = [](float seen) { return DARKER * log2At(std::min(seen, FULL_SIGHT) / FULL_SIGHT); };
  const auto aim = [&](float seen) { return log2At(like / seen) + (outside ? std::max(dimmer(seen), MOONLIT) : dimmer(seen)); };
  float wish = aim(lux);
  if (!outside && night) {                              // a dark room has windows: eyes don't get used to it beyond what is seen through them
    const float there = std::max(sum(usualAt(static_cast<int>(room.zones.size()) - 1, outer)) * PI * LUMENS, 1e-4f);
    wish = std::min(wish, log2At(GLIMPSE * likeOut / there) + std::max(dimmer(there), MOONLIT));
  }
  // Lightning is too quick for eyes to get used to: it dazzles, and once it is gone they soon see as before.
  const float used = stops + dazzle + (wish - stops - dazzle) * ease(1.5f);
  dazzle *= 1 - ease(7);
  if (flash > 0) dazzle = std::max(dazzle, used - aim(all) - 1.5f);
  stops = used - dazzle;
}

void Daylight::update(float seconds, Vec3 eye) {
  const int found = zoneAt(eye);
  if (found >= 0) zone = found;
  if (from) {
    part = std::min(1.0f, part + seconds / FADING);
    if (part < 1) { moment = between(*from, *to, std::max(part * part * (3 - 2 * part), 1e-4f)); tell(); return; }
    moment = after; stops = stopsAfter;
    from.reset(); to.reset();
    if (kind == Lamps::Steady) lampPart = moment.lit ? 1 : 0;
  }
  if (kind != Lamps::Steady) stepLamps(seconds);
  stepEyes(entered ? seconds : 0);                // at first they are used to it already
  entered = true;
  tell();
}

float Daylight::lux(int zone_) const {
  const Parts now = parts();
  const auto one = usualAt(std::max(zone_, 0), moment.outer);
  return (one[0] * now.day + one[1] * now.sun + one[2] * now.lamp) * PI * LUMENS;
}

void Daylight::tell() {
  Parts now = parts();
  const float outer = plain && !from ? moment.outer : outerNow();
  const float lift = plain ? 1 : std::pow(std::max(1.0f, (extra + fires) * STILL_SEEN / std::max(lux(0), 1e-4f)), 1 - out);         // only of the rooms: outside it stays night
  // Outside less so, but it never goes black for what is seen of it from a room.
  const float beyond = plain ? 1 : std::max(std::pow(std::max(1.0f, (extra + fires) * STILL_OUT / std::max(lux(static_cast<int>(room.zones.size()) - 1), 1e-4f)), out) / lift, 0.25f * (1 - out));
  now.day *= lift; now.lamp *= lift;
  const auto& yard = moment.usual.back();
  for (std::size_t k = 0; k < CHANNELS; k++) { light.day[k] = moment.day[k] * now.day; light.bulbs[k] = moment.bulbs[k] * now.lamp; }
  light.skyOut = moment.ratio * (outer * beyond); light.lampOut = moment.lampOut * beyond; light.outer = outer;
  if (!from) {                                    // by day the yard is drawn darker than it is: a beam in it just as much, or it would outshine the sun
    const float share = moment.dark || plain ? 1 : outer / std::max(moment.outer, 1e-6f);
    beamShare = beamShare < 0 ? share : beamShare + (share - beamShare) * 0.05f;
  }
  light.beamOut = std::max(beamShare, 0.0f) * beyond;
  light.tint = moment.tint * (now.day * outer * beyond);
  light.usualLight = std::max(moment.usual[0][0] * now.day + moment.usual[0][1] * now.lamp, 1e-6f);
  light.usualOut = std::max((yard[0] * now.day * outer + yard[1] * now.lamp) * beyond, 1e-6f);
  light.sunColour = moment.sun * now.sun; light.sunOn = moment.sunny && lum(light.sunColour) > 0; light.sunWay = moment.sunWay; light.sunSoft = moment.soft;
  light.air = moment.air;
  light.turning = from.has_value();
  light.exposure = std::exp2(moment.exposure + (from ? 0 : stops));
  light.glow = from || plain ? 1 : std::min(1.0f, std::exp2(-stops));
}

}  // namespace engine
