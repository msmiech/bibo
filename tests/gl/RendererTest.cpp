#include <GL/glew.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_container_properties.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>

#include "Render/Renderer.hpp"
#include "TestSupport.hpp"

using bibo::render::CameraView;
using bibo::render::FrameUniforms;
using bibo::render::RenderableScene;
using bibo::render::Renderer;
using bibo::render::RenderSettings;
using bibo::test::AssetWorkingDirectory;
using bibo::test::GlContext;
using glm::vec3;

namespace {
const int kWidth = 320, kHeight = 180;
const vec3 kAhead(0.0f, 0.0f, -1.0f);

/**
 * Rectangles of one color in front of a camera that looks along -z, nothing
 * else. Where nothing is drawn, there is the (black) sky.
 */
class RectangleScene : public RenderableScene {
 public:
  struct Rectangle {
    int x, y, width, height;  // pixels, from the bottom left corner
    vec3 color;
    float depth = 1.0f;  // of the depth buffer, 1: the sky
  };

  RectangleScene(vec3 to_sun, std::vector<Rectangle> rectangles)
      : to_sun_(glm::normalize(to_sun)), rectangles_(std::move(rectangles)) {}

  CameraView GetCameraView() override {
    CameraView camera;
    camera.aspect_ratio = static_cast<float>(kWidth) / kHeight;
    camera.view = glm::lookAt(vec3(0.0f), kAhead, vec3(0.0f, 1.0f, 0.0f));
    camera.projection = glm::perspective(glm::radians(camera.field_of_view),
                                         camera.aspect_ratio, 0.1f, 1000.0f);
    return camera;
  }
  void FillFrameUniforms(FrameUniforms& uniforms) override {
    uniforms.sun_direction_shadows = glm::vec4(to_sun_, 0.0f);
    uniforms.sun_color_normal_mapping = glm::vec4(5.0f, 4.0f, 3.0f, 0.0f);
  }
  void PrepareFrame() override {}
  void DrawShadowCasters(const bibo::render::ShadowCascade&) override {}
  void DrawMain(const RenderSettings&) override {
    glEnable(GL_SCISSOR_TEST);
    for (const Rectangle& rectangle : rectangles_) {
      glScissor(rectangle.x, rectangle.y, rectangle.width, rectangle.height);
      glClearColor(rectangle.color.r, rectangle.color.g, rectangle.color.b,
                   1.0f);
      glClearDepth(rectangle.depth);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    glClearDepth(1.0);
    glDisable(GL_SCISSOR_TEST);
  }

 private:
  vec3 to_sun_;
  std::vector<Rectangle> rectangles_;
};

RectangleScene::Rectangle Everywhere(float gray, float depth = 1.0f) {
  return {0, 0, kWidth, kHeight, vec3(gray), depth};
}

/**
 * The final image of a scene
 */
class Image {
 public:
  Image(RenderableScene& scene, const RenderSettings& settings)
      : rgba_(static_cast<std::size_t>(kWidth) * kHeight * 4) {
    bibo::render::GlTexture texture;
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, kWidth, kHeight);
    bibo::render::GlFramebuffer framebuffer;
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           texture, 0);
    REQUIRE(glCheckFramebufferStatus(GL_FRAMEBUFFER) ==
            GL_FRAMEBUFFER_COMPLETE);
    // A new renderer: the eyes are adapted to the image at once
    Renderer renderer(kWidth, kHeight);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    renderer.Render(scene, settings, 1.0f / 60.0f);
    glReadPixels(0, 0, kWidth, kHeight, GL_RGBA, GL_UNSIGNED_BYTE,
                 rgba_.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }

  /**
   * Average color (0 to 255) of the 9 x 9 pixels around a point (without the
   * noise of the dithering)
   */
  vec3 At(int x, int y) const {
    vec3 sum(0.0f);
    for (int j = y - 4; j <= y + 4; ++j) {
      for (int i = x - 4; i <= x + 4; ++i) {
        std::size_t index = (static_cast<std::size_t>(j) * kWidth + i) * 4;
        sum += vec3(rgba_[index], rgba_[index + 1], rgba_[index + 2]);
      }
    }
    return sum / 81.0f;
  }

 private:
  std::vector<unsigned char> rgba_;
};

float Brightness(vec3 color) {
  return glm::dot(color, vec3(0.2126f, 0.7152f, 0.0722f));
}

RenderSettings WithBloom(bool bloom) {
  RenderSettings settings;
  settings.shadows = false;
  settings.bloom = bloom;
  return settings;
}
}  // namespace

TEST_CASE("A bright light has a glow that gets fainter with the distance",
          "[gl][renderer]") {
  GlContext gl(kWidth, kHeight);
  AssetWorkingDirectory assets;
  // The sun is behind the camera: no shafts of sunlight
  RectangleScene scene(
      -kAhead, {Everywhere(0.1f), {150, 80, 20, 20, vec3(12.0f, 8.0f, 2.0f)}});
  Image without(scene, WithBloom(false)), with(scene, WithBloom(true));
  auto glow = [&](int distance) {
    return Brightness(with.At(170 + distance, 90)) -
           Brightness(without.At(170 + distance, 90));
  };
  CAPTURE(glow(8), glow(30), glow(60), glow(140));
  CHECK(glow(8) > 10.0f);
  // Wide: it does not end after a few pixels
  CHECK(glow(30) > 2.0f);
  CHECK(glow(8) > glow(30));
  CHECK(glow(30) > glow(60));
  CHECK(glow(140) < 2.0f);
  // In the color of the light
  vec3 halo = with.At(178, 90) - without.At(178, 90);
  CHECK(halo.r > halo.b);
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}

TEST_CASE("The sun shines past the trees in shafts", "[gl][renderer]") {
  GlContext gl(kWidth, kHeight);
  AssetWorkingDirectory assets;
  // Far hills below the horizon, too dark for the bloom
  const float gray = 0.05f, far_away = 0.9995f;
  const RectangleScene::Rectangle hills = {0,           0,          kWidth,
                                           kHeight / 2, vec3(gray), far_away};
  // The sun is ahead, above the horizon
  const vec3 sun(0.0f, 0.3f, -1.0f);
  // What the shafts add to the image below the sun
  auto light = [&](vec3 to_sun,
                   std::vector<RectangleScene::Rectangle> rectangles) {
    RectangleScene scene(to_sun, std::move(rectangles));
    Image without(scene, WithBloom(false)), with(scene, WithBloom(true));
    return Brightness(with.At(160, 60)) - Brightness(without.At(160, 60));
  };
  const float open = light(sun, {Everywhere(gray), hills});
  // A tree in front of the sun
  const float behind_tree = light(
      sun,
      {Everywhere(gray), hills, {110, 0, 100, kHeight, vec3(gray), far_away}});
  CAPTURE(open, behind_tree);
  CHECK(open > 5.0f);
  CHECK(behind_tree < 0.3f * open);
  // Away from the sun there are none
  CHECK_THAT(light(-sun, {Everywhere(gray), hills}),
             Catch::Matchers::WithinAbs(0.0f, 0.01f));
  CHECK_THAT(light(vec3(1.0f, 0.0f, -0.01f), {Everywhere(gray), hills}),
             Catch::Matchers::WithinAbs(0.0f, 0.01f));
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}

TEST_CASE("The color grading turns shadows cool and highlights warm",
          "[gl][renderer]") {
  GlContext gl(kWidth, kHeight);
  AssetWorkingDirectory assets;
  // Neutral grays from black to bright, next to each other in the middle (the
  // vignette is the same for all)
  const std::vector<float> grays = {0.0f, 0.02f, 0.06f, 0.18f, 0.5f, 1.0f};
  std::vector<RectangleScene::Rectangle> strips = {Everywhere(0.15f)};
  for (std::size_t i = 0; i < grays.size(); ++i) {
    strips.push_back(
        {100 + 20 * static_cast<int>(i), 70, 20, 40, vec3(grays[i])});
  }
  RectangleScene scene(-kAhead, strips);
  Image image(scene, WithBloom(false));
  std::vector<vec3> colors;
  for (std::size_t i = 0; i < grays.size(); ++i) {
    colors.push_back(image.At(110 + 20 * static_cast<int>(i), 90));
  }
  CAPTURE(colors);
  for (std::size_t i = 1; i < colors.size(); ++i) {
    CHECK(Brightness(colors[i]) > Brightness(colors[i - 1]) + 5.0f);
  }
  // The darkest parts are a deep blue instead of black, but still dark
  CHECK(colors[0].b > colors[0].r + 2.0f);
  CHECK(Brightness(colors[0]) < 30.0f);
  CHECK(colors[1].b > colors[1].r);
  CHECK(colors[4].r > colors[4].b);
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());

  SECTION("Without HDR the colors are left alone") {
    RenderSettings settings = WithBloom(true);
    settings.hdr = false;
    Image plain(scene, settings);
    vec3 middle = plain.At(170, 90);  // 0.18
    CHECK_THAT(middle.r, Catch::Matchers::WithinAbs(
                             255.0f * std::pow(0.18f, 1.0f / 2.2f), 1.5f));
    CHECK_THAT(middle.b, Catch::Matchers::WithinAbs(middle.r, 0.5f));
  }
}

TEST_CASE("The renderer leaves the blend function as it was",
          "[gl][renderer]") {
  GlContext gl(kWidth, kHeight);
  AssetWorkingDirectory assets;
  RectangleScene scene(kAhead, {Everywhere(0.2f)});
  glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_COLOR, GL_ZERO, GL_ONE);
  Image image(scene, WithBloom(true));
  GLint source = 0, destination = 0, source_alpha = -1, destination_alpha = 0;
  glGetIntegerv(GL_BLEND_SRC_RGB, &source);
  glGetIntegerv(GL_BLEND_DST_RGB, &destination);
  glGetIntegerv(GL_BLEND_SRC_ALPHA, &source_alpha);
  glGetIntegerv(GL_BLEND_DST_ALPHA, &destination_alpha);
  CHECK(source == GL_ONE);
  CHECK(destination == GL_ONE_MINUS_SRC_COLOR);
  CHECK(source_alpha == GL_ZERO);
  CHECK(destination_alpha == GL_ONE);
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}
