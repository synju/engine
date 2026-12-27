// The plot around a building: how large it is, its edges and gate, the ground, and what stands and grows about. It is worked
// out as if the gate were in front, at the low end of y, and then turned to the side it is really on.
#pragma once

#include <functional>
#include <set>

#include "room.h"

namespace maker {

constexpr double LEVEL = -0.012;                  // the ground, a hair under the floor inside
constexpr double BEYOND = 7.0;                    // how far the ground goes on behind the edges

/** A garage against one of the walls, in the room's directions. front: the way its doors face. */
struct Annex { std::size_t face; int front; Box box; };
std::optional<Annex> chooseAnnex(Room& room, std::vector<Face>& faces);

/** The sizes of a roof, as its model wants them. */
Value shapeValue(const RoofShape& shape);
Value edgesValue(const std::vector<Edge>& edges);

/** share: 0 for a bare yard, 1 where all that is not built or driven on is garden. */
struct Garden {
  enum class Kept { Neat, LivedIn, Overgrown };
  double share = 0;
  Kept kept = Kept::Neat;
  bool all = false;
  std::vector<std::int64_t> looks;
  std::vector<Box> lawns;
  struct Bed { Box box; int back; };              // back: which way
  std::vector<Bed> beds;
  std::optional<Box> patio;
  bool neat() const { return kept == Kept::Neat; }
  bool overgrown() const { return kept == Kept::Overgrown; }
  double by(double neat_, double lived, double wild) const { return kept == Kept::Neat ? neat_ : kept == Kept::LivedIn ? lived : wild; }
};

/** The box around a thing seen from above, turned that many degrees. */
Box footOf(const Part& part, double turn);

/** Puts things in place in one's own directions: those of the plot, or of a shed on it. */
class Frame {
public:
  virtual ~Frame() = default;
  virtual Place matrix(double x, double y, double z = LEVEL, double degrees = 0, const Triple& scale = {1, 1, 1}, double lean = 0) const = 0;
  virtual Box outward(const Box& box) const = 0;
};

/** The roof of another building on or beside the plot. */
struct Building { int quarters = 0; double slope = 0; int cover = 0; double over = 0.12; };

class Plot : public Frame {
public:
  Plot(Room& room, std::vector<Face>& faces, const std::vector<Box>& rooms, const std::optional<Annex>& annex);

  Place matrix(double x, double y, double z = LEVEL, double degrees = 0, const Triple& scale = {1, 1, 1}, double lean = 0) const override;
  Box outward(const Box& one) const override { return turnedBox(one, quarters); }
  Box inward(const Box& one) const { return turnedBox(one, -quarters); }

private:
  struct Exit { int side; Spot at; double wide; };                         // a door: the side it is on, where along it
  struct Garage { Box box; int cars; bool annex; };
  struct Shed { Box box; int side; double wide, deep, door; int way; };    // side: what its back is to
  /** What a stretch of edge is made of. top: another shape on it, or the fence that stands on it. */
  struct Kind {
    enum class Of { Fence, Wall, Neighbour, Hedge } of;
    int v; double tall; int top = -1, fence = -1;
    std::int64_t look = 0;
    int id = 0;
    bool alike(const Kind& o) const { return of == o.of && v == o.v; }
    bool same(const Kind& o) const { return alike(o) && tall == o.tall && top == o.top && fence == o.fence && look == o.look; }
  };
  struct SolidFace { int side; double line, a, b, near; Face face; };
  struct Opened { int side; double spot, z, wide, tall; };
  struct Standing { std::optional<int> v{}; double near = 0.8; int tries = 40; bool flat = false; std::optional<Spot> by{}; bool stray = false; };
  using Hangs = std::vector<std::pair<std::string, std::pair<int, double>>>;                       // name, shape, height
  using Wishes = std::vector<std::pair<std::string, std::optional<int>>>;
  using Good = std::function<bool(double, double)>;

  // plots.cpp
  Exit wayOut(const Face& face, const Face::Out& hole) const;
  void size(bool own);
  void gatePlace();
  bool isFree(const Box& one, double inset = 0.1) const { return isFree(one, inset, taken); }
  bool isFree(const Box& one, double inset, const std::vector<Box>& among) const;
  bool standOn(const std::string& name, const Standing& how);
  void things();

  // edges.cpp
  Kind kind(const std::vector<Kind>& but = {}, bool front = false);
  void edges();
  static Spot along(int side, double line, double spot) { return side % 2 == 0 ? Spot{spot, line} : Spot{line, spot}; }
  void panels(int side, double line, double a, double b, int v, std::int64_t look, double tall = 1, double z = LEVEL, bool topping = false);
  void stretch(int side, double line, double a, double b, const Kind& what);
  void hangGate(const Kind& what);
  Face building(const Box& one, int v, std::int64_t look, double high, int seen, const std::vector<Opened>& holes = {}, const Building& roof = {}, bool solid = true);

  // ground.cpp
  void grounds(std::vector<Face>& faces);
  std::vector<Box> path();
  void lay(const std::string& what, const std::vector<Box>& boxes);

  // sheds.cpp
  int real(int side) const { return quarter(side - quarters); }
  void findShed();
  std::vector<Box> wayToShed() const;
  void shedAndInside();
  void garageAndInside();
  void cars();
  void park(int shape, const Place& where);
  void fill(const Frame& in, const Box& box, int door, const Wishes& wishes, const Hangs& hung, std::vector<Box>& full);
  void fenceIn(const Frame& in, const Box& box, double thick, double high, int door, const std::vector<Triple>& open, double top);

  // garden.cpp
  void chooseGarden();
  void gardenGround(std::vector<Face>& faces, const std::string& pathKind);
  void lawns();
  void patio();
  void beds(std::vector<Face>& faces);
  void grow(const std::string& name, int v, double x, double y, double scale = 1, std::optional<double> turn = {}, std::optional<double> tall = {}, std::optional<std::int64_t> look = {}, double z = LEVEL);
  bool onLawn(double x, double y, double reach = 0) const;
  double fromWalls(double x, double y) const;     // the shed too
  double reachOf(const char* name, int v) const;  // how far it goes to any side
  void trees();
  void leaves(double x, double y);
  void fillBeds();
  void seats();
  void bushes();
  void onWalls(std::vector<Face>& faces);
  void wild(std::vector<Face>& faces);
  void plant(std::vector<Face>& faces);
  void hedge(int side, double line, double a, double b, int v, std::int64_t look, double tall);

  // overhead.cpp
  void posts();
  void power(std::vector<Face>& faces);
  bool clearAbove(const Triple& spot, double reach) const;

  Room& room;
  Dice& dice;
  std::vector<Box> rooms;                         // in the plot's directions, as all below
  int quarters = 0;
  Box house{}, box{};
  std::optional<Exit> big, doorOut;
  std::optional<Garage> garage;
  std::optional<Shed> shed;
  bool drive = false;
  double much = 1, wide = 0, gate = 0;            // how full it is; how wide the gate is, and where
  double full = 0, low = 0;                       // the two heights of its edges
  std::vector<Box> taken, margin, built, drives, ways;                     // ways: what stays open whatever happens
  std::optional<Box> lane;
  Garden garden;
  std::set<int> neighbours;                       // sides where another building stands
  std::vector<SolidFace> solidFaces;
  std::vector<std::pair<std::string, std::pair<int, std::int64_t>>> looks; // of each kind of ground
  std::vector<Box> laid;
  std::vector<std::array<double, 4>> wires;       // where power lines run
  std::vector<Spot> masts;
  int kinds = 0;
};

}  // namespace maker
