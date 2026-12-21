#include "TextRenderer.hpp"

#include <ft2build.h>

#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <utility>

#include "RenderUtil.hpp"
#include FT_FREETYPE_H

namespace bibo::render {

namespace {
const int kFontSize = 48;  // pixels
}

TextRenderer::TextRenderer(const char* font_file)
    : shader_("Shader/text_shader.vert", "Shader/text_shader.frag") {
  LoadGlyphs(font_file);
  glBindVertexArray(vertex_array_);
  glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer_);
  // Two triangles per glyph: x, y, u, v
  glBufferData(GL_ARRAY_BUFFER, 6 * sizeof(glm::vec4), nullptr,
               GL_DYNAMIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), nullptr);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);
}

void TextRenderer::LoadGlyphs(const char* font_file) {
  FT_Library library;
  if (FT_Init_FreeType(&library)) {
    std::cout << "ERROR: Could not initialize FreeType" << std::endl;
    return;
  }
  FT_Face face;
  if (FT_New_Face(library, font_file, 0, &face)) {
    std::cout << "ERROR: Could not load the font" << std::endl;
    FT_Done_FreeType(library);
    return;
  }
  FT_Set_Pixel_Sizes(face, 0, kFontSize);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);  // the glyphs have 1 byte per pixel
  for (int c = 0; c < 128; ++c) {
    if (FT_Load_Char(face, static_cast<FT_ULong>(c), FT_LOAD_RENDER)) {
      std::cout << "ERROR: Could not load the glyph " << c << std::endl;
      continue;
    }
    const FT_GlyphSlot slot = face->glyph;
    Glyph glyph;
    glyph.size = glm::vec2(slot->bitmap.width, slot->bitmap.rows);
    glyph.bearing = glm::vec2(slot->bitmap_left, slot->bitmap_top);
    glyph.advance = static_cast<float>(slot->advance.x >> 6);  // 1/64 pixels
    glBindTexture(GL_TEXTURE_2D, glyph.texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, slot->bitmap.width,
                 slot->bitmap.rows, 0, GL_RED, GL_UNSIGNED_BYTE,
                 slot->bitmap.buffer);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glyphs_.emplace(static_cast<char>(c), std::move(glyph));
  }
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);  // the default
  glBindTexture(GL_TEXTURE_2D, 0);
  FT_Done_Face(face);
  FT_Done_FreeType(library);
}

void TextRenderer::Resize(int width, int height) {
  shader_.Enable();
  shader_.Set("projection", glm::ortho(0.0f, static_cast<float>(width), 0.0f,
                                       static_cast<float>(height)));
}

void TextRenderer::Draw(const std::string& text, glm::vec2 position,
                        float scale, glm::vec3 color) const {
  ScopedCapability blend(GL_BLEND, true);
  // The text is always in front of the scene
  ScopedCapability depth_test(GL_DEPTH_TEST, false);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  shader_.Enable();
  shader_.Set("textColor", color);
  glActiveTexture(GL_TEXTURE0);
  glBindVertexArray(vertex_array_);
  glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer_);
  for (char c : text) {
    auto found = glyphs_.find(c);
    if (found == glyphs_.end()) {
      continue;  // e.g. non-ASCII characters in the name of a gamepad
    }
    const Glyph& glyph = found->second;
    float left = position.x + glyph.bearing.x * scale;
    float top = position.y + glyph.bearing.y * scale;
    float right = left + glyph.size.x * scale;
    float bottom = top - glyph.size.y * scale;
    const glm::vec4 vertices[] = {
        {left, top, 0.0f, 0.0f},     {left, bottom, 0.0f, 1.0f},
        {right, bottom, 1.0f, 1.0f}, {left, top, 0.0f, 0.0f},
        {right, bottom, 1.0f, 1.0f}, {right, top, 1.0f, 0.0f}};
    glBindTexture(GL_TEXTURE_2D, glyph.texture);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    position.x += glyph.advance * scale;
  }
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
}

}  // namespace bibo::render
