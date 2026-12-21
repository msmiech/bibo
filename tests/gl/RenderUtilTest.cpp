#include <GL/glew.h>

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <utility>
#include <vector>

#include "Render/GlObject.hpp"
#include "Render/RenderUtil.hpp"
#include "Render/TextRenderer.hpp"
#include "Resources/Shader.hpp"
#include "TestSupport.hpp"

using bibo::Shader;
using bibo::render::GlBuffer;
using bibo::render::ScopedCapability;
using bibo::render::TextRenderer;
using bibo::test::AssetWorkingDirectory;
using bibo::test::GlContext;
using glm::vec2;
using glm::vec3;

namespace {
const int kWidth = 320, kHeight = 200;

/**
 * @return Number of pixels of the window that are not black, per column
 */
std::vector<int> LitPixels() {
  std::vector<std::array<unsigned char, 4>> pixels(kWidth * kHeight);
  glReadPixels(0, 0, kWidth, kHeight, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  std::vector<int> columns(kWidth);
  for (int i = 0; i < kWidth * kHeight; ++i) {
    columns[i % kWidth] += pixels[i][0] > 127 ? 1 : 0;
  }
  return columns;
}

int Sum(const std::vector<int>& columns, int from, int to) {
  int sum = 0;
  for (int i = from; i < to; ++i) {
    sum += columns[i];
  }
  return sum;
}
}  // namespace

TEST_CASE("An OpenGL object is deleted once, by its last owner", "[gl]") {
  GlContext gl;
  GLuint first_name, second_name;
  {
    GlBuffer first, second;
    first_name = first;
    second_name = second;
    glBindBuffer(GL_ARRAY_BUFFER, first);  // creates the buffer
    glBindBuffer(GL_ARRAY_BUFFER, second);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    GlBuffer moved(std::move(first));
    CHECK(moved == first_name);
    // The old buffer of second must not leak
    second = std::move(moved);
    CHECK(second == first_name);
    CHECK(glIsBuffer(first_name));
  }
  CHECK_FALSE(glIsBuffer(first_name));
  CHECK_FALSE(glIsBuffer(second_name));
  CHECK(gl.Errors().empty());
}

TEST_CASE("A scoped capability is restored to what it was", "[gl]") {
  GlContext gl;
  for (bool before : {false, true}) {
    before ? glEnable(GL_BLEND) : glDisable(GL_BLEND);
    for (bool inside : {false, true}) {
      {
        ScopedCapability blend(GL_BLEND, inside);
        CHECK(glIsEnabled(GL_BLEND) == inside);
      }
      CHECK(glIsEnabled(GL_BLEND) == before);
    }
  }
}

TEST_CASE("The uniforms of a shader are set by their name", "[gl][shader]") {
  AssetWorkingDirectory assets;
  GlContext gl;
  Shader shader("Shader/text_shader.vert", "Shader/text_shader.frag");
  shader.Enable();
  GLint program;
  glGetIntegerv(GL_CURRENT_PROGRAM, &program);
  shader.Set("textColor", vec3(0.25f, 0.5f, 0.75f));
  vec3 color;
  glGetUniformfv(program, glGetUniformLocation(program, "textColor"),
                 &color[0]);
  CHECK(color == vec3(0.25f, 0.5f, 0.75f));

  glm::mat4 projection(1.0f);
  projection[3] = glm::vec4(1.0f, 2.0f, 3.0f, 4.0f);
  shader.Set("projection", projection);
  glm::mat4 result;
  glGetUniformfv(program, glGetUniformLocation(program, "projection"),
                 &result[0][0]);
  CHECK(result == projection);

  // e.g. a uniform that only one of several shaders has
  shader.Set("doesNotExist", 1.0f);
  CHECK(gl.Errors().empty());
}

TEST_CASE("Text is drawn where it begins and leaves the state alone", "[gl]") {
  AssetWorkingDirectory assets;
  GlContext gl(kWidth, kHeight);
  glViewport(0, 0, kWidth, kHeight);
  glEnable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  const vec3 white(1.0f);

  SECTION("With the font") {
    TextRenderer text;
    text.Resize(kWidth, kHeight);
    text.Draw("HH", vec2(100.0f, 50.0f), 1.0f, white);
    std::vector<int> once = LitPixels();
    CHECK(Sum(once, 0, 100) == 0);
    CHECK(Sum(once, 100, kWidth) > 200);
    // Characters that the font does not have are left out
    glClear(GL_COLOR_BUFFER_BIT);
    text.Draw("H\u00e4H", vec2(100.0f, 50.0f), 1.0f, white);
    CHECK(LitPixels() == once);
    // Half as large: a quarter of the pixels
    glClear(GL_COLOR_BUFFER_BIT);
    text.Draw("HH", vec2(100.0f, 50.0f), 0.5f, white);
    CHECK(Sum(LitPixels(), 0, kWidth) < Sum(once, 0, kWidth) / 2);
  }
  SECTION("Without it nothing is drawn, the game goes on") {
    TextRenderer text("Font/missing.ttf");
    text.Resize(kWidth, kHeight);
    text.Draw("HH", vec2(100.0f, 50.0f), 1.0f, white);
    CHECK(Sum(LitPixels(), 0, kWidth) == 0);
  }
  CHECK(glIsEnabled(GL_DEPTH_TEST));
  CHECK_FALSE(glIsEnabled(GL_BLEND));
  GLint alignment;
  glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
  CHECK(alignment == 4);
  CHECK(gl.Errors().empty());
}
