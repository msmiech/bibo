#include "CrystalDecorators.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/PropertyDefinition.h>
#include <RmlUi/Core/RenderManager.h>

#include <functional>
#include <utility>

#include "Crystal.hpp"

namespace bibo::ui {

namespace {
glm::vec4 ToVector(Rml::Colourb color) {
  return glm::vec4(color.red, color.green, color.blue, color.alpha) / 255.0f;
}

/**
 * Draws a shape on the padding area of an element
 */
class ShapeDecorator : public Rml::Decorator {
 public:
  using Build = std::function<Shape(glm::vec2 size, Rml::Element& element)>;

  explicit ShapeDecorator(Build build) : build_(std::move(build)) {}

  Rml::DecoratorDataHandle GenerateElementData(
      Rml::Element* element, Rml::BoxArea paint_area) const override {
    Rml::RenderManager* render_manager = element->GetRenderManager();
    if (render_manager == nullptr) {
      return INVALID_DECORATORDATAHANDLE;
    }
    const Rml::RenderBox box = element->GetRenderBox(paint_area);
    const Shape shape =
        build_(glm::vec2(box.GetFillSize().x, box.GetFillSize().y), *element);
    const float opacity = element->GetComputedValues().opacity();
    Rml::Mesh mesh;
    mesh.vertices.reserve(shape.vertices.size());
    for (const ShapeVertex& vertex : shape.vertices) {
      const glm::vec4 color =
          glm::clamp(vertex.color, 0.0f, 1.0f) * 255.0f + 0.5f;
      mesh.vertices.push_back(
          {Rml::Vector2f(vertex.position.x, vertex.position.y) +
               box.GetFillOffset(),
           Rml::Colourb(
               static_cast<Rml::byte>(color.r), static_cast<Rml::byte>(color.g),
               static_cast<Rml::byte>(color.b), static_cast<Rml::byte>(color.a))
               .ToPremultiplied(opacity),
           Rml::Vector2f(0.0f, 0.0f)});
    }
    mesh.indices.assign(shape.indices.begin(), shape.indices.end());
    auto geometry = Rml::MakeUnique<Rml::Geometry>(
        render_manager->MakeGeometry(std::move(mesh)));
    return reinterpret_cast<Rml::DecoratorDataHandle>(geometry.release());
  }

  void ReleaseElementData(Rml::DecoratorDataHandle data) const override {
    Rml::UniquePtr<Rml::Geometry> geometry(
        reinterpret_cast<Rml::Geometry*>(data));
  }

  void RenderElement(Rml::Element* element,
                     Rml::DecoratorDataHandle data) const override {
    reinterpret_cast<Rml::Geometry*>(data)->Render(
        element->GetAbsoluteOffset(Rml::BoxArea::Border));
  }

 private:
  Build build_;
};
}  // namespace

CrystalInstancer::CrystalInstancer()
    : top_(RegisterProperty("top", "#ffffff").AddParser("color").GetId()),
      bottom_(RegisterProperty("bottom", "#ffffff").AddParser("color").GetId()),
      light_(RegisterProperty("light", "#ffffff").AddParser("color").GetId()),
      point_(RegisterProperty("point", "0px").AddParser("length").GetId()),
      bevel_(RegisterProperty("bevel", "0px").AddParser("length").GetId()) {
  RegisterShorthand("decorator", "top, bottom, light, point, bevel",
                    Rml::ShorthandType::FallThrough);
}

Rml::SharedPtr<Rml::Decorator> CrystalInstancer::InstanceDecorator(
    const Rml::String&, const Rml::PropertyDictionary& properties,
    const Rml::DecoratorInstancerInterface&) {
  auto color = [&](Rml::PropertyId id) {
    return ToVector(properties.GetProperty(id)->Get<Rml::Colourb>());
  };
  const glm::vec4 top = color(top_), bottom = color(bottom_),
                  light = color(light_);
  const Rml::NumericValue point =
      properties.GetProperty(point_)->GetNumericValue();
  const Rml::NumericValue bevel =
      properties.GetProperty(bevel_)->GetNumericValue();
  return Rml::MakeShared<ShapeDecorator>(
      [=](glm::vec2 size, Rml::Element& element) {
        return BuildCrystal(size, {.top = top,
                                   .bottom = bottom,
                                   .light = light,
                                   .point = element.ResolveLength(point),
                                   .bevel = element.ResolveLength(bevel)});
      });
}

HoneycombInstancer::HoneycombInstancer()
    : color_(RegisterProperty("color", "#ffffff").AddParser("color").GetId()),
      radius_(RegisterProperty("radius", "0px").AddParser("length").GetId()) {
  RegisterShorthand("decorator", "color, radius",
                    Rml::ShorthandType::FallThrough);
}

Rml::SharedPtr<Rml::Decorator> HoneycombInstancer::InstanceDecorator(
    const Rml::String&, const Rml::PropertyDictionary& properties,
    const Rml::DecoratorInstancerInterface&) {
  const glm::vec4 color =
      ToVector(properties.GetProperty(color_)->Get<Rml::Colourb>());
  const Rml::NumericValue radius =
      properties.GetProperty(radius_)->GetNumericValue();
  return Rml::MakeShared<ShapeDecorator>(
      [=](glm::vec2 size, Rml::Element& element) {
        return BuildHoneycomb(size, color, element.ResolveLength(radius));
      });
}

}  // namespace bibo::ui
