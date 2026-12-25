#ifndef BIBO_UI_CRYSTALDECORATORS_HPP_
#define BIBO_UI_CRYSTALDECORATORS_HPP_
#include <RmlUi/Core/Decorator.h>
#include <RmlUi/Core/PropertyDictionary.h>

namespace bibo::ui {
/**
 * Decorators for the style sheets, with the shapes of Crystal.hpp:
 *
 *   decorator: crystal(<top> <bottom> <light> <point> <bevel>);
 *   decorator: honeycomb(<color> <radius>);
 *
 * Must be created after Rml::Initialise (they look up its parsers), registered
 * with Rml::Factory before a style sheet uses them and live until
 * Rml::Shutdown.
 */
class CrystalInstancer : public Rml::DecoratorInstancer {
 public:
  CrystalInstancer();
  Rml::SharedPtr<Rml::Decorator> InstanceDecorator(
      const Rml::String& name, const Rml::PropertyDictionary& properties,
      const Rml::DecoratorInstancerInterface& instancer_interface) override;

 private:
  Rml::PropertyId top_, bottom_, light_, point_, bevel_;
};

class HoneycombInstancer : public Rml::DecoratorInstancer {
 public:
  HoneycombInstancer();
  Rml::SharedPtr<Rml::Decorator> InstanceDecorator(
      const Rml::String& name, const Rml::PropertyDictionary& properties,
      const Rml::DecoratorInstancerInterface& instancer_interface) override;

 private:
  Rml::PropertyId color_, radius_;
};
}  // namespace bibo::ui

#endif  // BIBO_UI_CRYSTALDECORATORS_HPP_
