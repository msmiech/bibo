#ifndef BIBO_SCENE_FURRYMODEL_HPP_
#define BIBO_SCENE_FURRYMODEL_HPP_
#include <cstddef>
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <vector>

#include "../Resources/SkinnedModel.hpp"

namespace bibo {
namespace scene {
/**
 * An animal for the renderer of the bear (the same skin shading, eyes and fur
 * strands), made of parts that move separately (e.g. the upper and the lower
 * half of a leg). Drawn by the FurryRenderer. Every vertex belongs to a part
 * and is in the space of that part. Close to a joint it can follow a second
 * part as well, so the skin bends there and does not break apart.
 */
struct FurryModel {
  // Per vertex
  std::vector<glm::vec3> positions;
  std::vector<glm::vec3> normals;
  // like SkinnedModel: linear color, fur length (0 to 1); for the eyes the
  // direction in eye space
  std::vector<glm::vec4> colors;
  std::vector<float> surfaces;  // SkinnedModel::Surface
  // index of the part (into the matrices of FurryRenderer::SetPose)
  std::vector<int> parts;
  // A second part that moves the vertex as well, and how much (0: not at all,
  // 0.5: as much as its own part)
  std::vector<int> blend_parts;
  std::vector<float> blend_weights;
  // direction of the fur and the spines (model space)
  std::vector<glm::vec3> combs;
  std::vector<bool> spines;  // the strands of this vertex are spines (else fur)
  std::vector<unsigned int> indices;  // 3 per triangle
  // where the spines grow (3 indices per triangle)
  std::vector<unsigned int> spine_triangles;
  std::vector<unsigned int> fur_triangles;  // where the fur grows
  // Origins of the parts in the space of the model at rest, where no part is
  // turned (indexed by part). Empty: no vertex follows a second part.
  std::vector<glm::vec3> joints;

  /**
   * The vertices in the space of the model at rest
   */
  std::vector<glm::vec3> RestPositions() const;

  /**
   * Where a vertex is and how its normal and its fur are turned
   */
  struct Placement {
    glm::vec3 position;
    glm::mat3 rotation;  // not normalized (with the scale of the parts)
  };
  /**
   * @param pose Model matrix of every part, indexed by parts
   */
  Placement Place(std::size_t vertex, const std::vector<glm::mat4>& pose) const;
};

/**
 * Builds a FurryModel from spheres, ellipsoids and surfaces around a center
 */
class FurryModelBuilder {
 public:
  explicit FurryModelBuilder(FurryModel& model) : model_(model) {}

  /**
   * A cross section of a Loft: an ellipse whose halves can be of different
   * height
   */
  struct Ring {
    glm::vec3 center;
    float side;  // half the width (along x)
    // Radius on the outer and on the inner side: of a body, which runs forward,
    // the back and the belly; of a leg, which runs down, the front and the back
    float outer, inner;
  };
  /**
   * A point on the surface of a Loft
   */
  struct LoftPoint {
    float t;             // 0 at the first ring, 1 at the second one, ...
    glm::vec3 position;  // space of the model
    glm::vec3 along;     // the direction in which it runs
    // Direction around the middle line (length 1): x to the left, y to the
    // outer side
    glm::vec2 around;
  };
  struct LoftLook {
    glm::vec4 color;     // see FurryModel::colors
    glm::vec3 comb;      // wanted direction of the fur (along the surface)
    float fluff = 0.0f;  // how much the fur stands off the surface
  };
  /**
   * Which parts move a loft: each one from its start on, with a smooth
   * transition around it
   */
  struct Bone {
    int part;
    float start;         // like LoftPoint::t (the first bone: everything)
    float blend = 0.5f;  // half the width of the transition
  };
  /**
   * A smooth, closed surface through rings (e.g. a body from the rump to the
   * neck, a leg, a tail), rounded off at both ends. In the space of the model
   * at rest: FurryModel::joints must be known. It grows fur.
   * @param around Vertices of a ring, steps: rings from one Ring to the next
   */
  void Loft(const std::vector<Ring>& rings, const std::vector<Bone>& bones,
            int around, int steps,
            const std::function<LoftLook(const LoftPoint&)>& look);

  /**
   * @param comb Direction of the fur (model space)
   * @return Index of the vertex
   */
  unsigned int Add(glm::vec3 position, glm::vec3 normal, glm::vec4 color,
                   resources::SkinnedModel::Surface surface, int part,
                   bool spine = false,
                   glm::vec3 comb = glm::vec3(0.0f, 0.0f, -1.0f));

  /**
   * Rings of latitude around the y axis, the vertices come from a function of
   * the direction
   * @param vertex Adds the vertex in a direction and returns its index
   * @return The first triangle (index into indices / 3)
   */
  template <typename Vertex>
  std::size_t Sphere(int longitude, int latitude, Vertex vertex) {
    const float pi = glm::pi<float>();
    std::size_t first_triangle = model_.indices.size() / 3;
    std::vector<unsigned int> grid;
    for (int i = 0; i <= latitude; ++i) {
      float polar = pi * static_cast<float>(i) / static_cast<float>(latitude);
      for (int j = 0; j <= longitude; ++j) {
        float azimuth = 2.0f * pi * static_cast<float>(j % longitude) /
                        static_cast<float>(longitude);
        grid.push_back(vertex(glm::vec3(std::sin(polar) * std::sin(azimuth),
                                        std::cos(polar),
                                        std::sin(polar) * std::cos(azimuth))));
      }
    }
    for (int i = 0; i < latitude; ++i) {
      for (int j = 0; j < longitude; ++j) {
        unsigned int a = grid[i * (longitude + 1) + j],
                     b = grid[(i + 1) * (longitude + 1) + j];
        unsigned int c = grid[(i + 1) * (longitude + 1) + j + 1],
                     d = grid[i * (longitude + 1) + j + 1];
        Triangle(a, b, c);
        Triangle(a, c, d);
      }
    }
    return first_triangle;
  }

  /**
   * @return The first triangle (index into indices / 3)
   */
  std::size_t Ellipsoid(glm::vec3 center, glm::vec3 radii, int longitude,
                        int latitude, glm::vec4 color,
                        resources::SkinnedModel::Surface surface, int part);
  /**
   * The triangle faces outwards (where its vertex normals point)
   */
  void Triangle(unsigned int a, unsigned int b, unsigned int c);
  /**
   * Normals of the vertices from the triangles (for surfaces whose shape is not
   * an ellipsoid)
   */
  void SmoothNormals(std::size_t first_triangle, std::size_t last_triangle);
  /**
   * Fur grows on the triangles (e.g. the ears)
   */
  void GrowFur(std::size_t first_triangle, std::size_t last_triangle);
  /**
   * The fur of the triangles lies along the surface in a direction (after
   * SmoothNormals)
   */
  void CombFur(std::size_t first_triangle, std::size_t last_triangle,
               glm::vec3 wanted);
  /**
   * Sorts the triangles into spine_triangles and fur_triangles: spines where
   * most of the vertices of a triangle have spines
   */
  void GrowFurAndSpines(std::size_t first_triangle, std::size_t last_triangle);
  std::size_t TriangleCount() const { return model_.indices.size() / 3; }

  /**
   * @return The direction closest to the wanted one that lies in the surface
   * (for the fur: combed along the surface)
   */
  static glm::vec3 CombAlong(glm::vec3 normal, glm::vec3 wanted);
  /**
   * Small dark eye, shaded like the eyes of the bear (the color is the
   * direction in eye space)
   * @param gaze Where it looks (model space, length 1)
   */
  void Eye(glm::vec3 center, glm::vec3 gaze, float radius, int part);
  /**
   * An ellipsoid with fur of one color and length (0 to 1), combed towards a
   * direction
   */
  void FurryEllipsoid(glm::vec3 center, glm::vec3 radii, glm::vec3 color,
                      float fur_length, glm::vec3 comb, int part);
  /**
   * The bare fingers or toes of a paw
   */
  struct Digits {
    glm::vec3 base;  // where they begin
    int count = 5;
    float width = 0.0f;   // between the outermost ones, where they begin
    float spread = 1.0f;  // angle between the outermost ones (radians)
    float length = 0.03f, thickness = 0.008f;  // (radius)
    float claw = 0.01f;                        // length of the claws
    glm::vec3 color = glm::vec3(0.0f), claw_color = glm::vec3(0.0f);
  };
  /**
   * They fan out forward and a bit down, each with a claw at its tip
   */
  void AddDigits(const Digits& digits, int part);

 private:
  FurryModel& model_;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_FURRYMODEL_HPP_
