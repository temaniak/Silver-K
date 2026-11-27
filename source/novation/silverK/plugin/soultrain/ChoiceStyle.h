#pragma once

#include "SoulTrainGlow.h"
#include <map>
#include <optional>

namespace soultrain {

inline constexpr float choiceFontSize=14.f;
inline constexpr int choiceFontWeight=400;
inline constexpr int choiceBoxHeight=38,setupControlHeight=37,choiceShadowMargin=8;
inline constexpr auto choiceMenuOpenProperty="soulTrainChoiceMenuOpen";
inline const juce::Colour choiceInk(0xff84ddf8);
inline const juce::Colour choiceOpenBorder(0xff91a7bd);

enum class ChoiceState { normal, hover, open };
enum class ChoiceGlow { none, normal, selection };

inline ChoiceState choiceState(bool enabled,bool open,bool hovered)
{
    if (!enabled) return ChoiceState::normal;
    return open?ChoiceState::open:hovered?ChoiceState::hover:ChoiceState::normal;
}

inline void paintFieldShadow(juce::Graphics& g,juce::Rectangle<int> bounds,juce::Colour ink,bool inset)
{
    if (bounds.isEmpty()) return;
    static std::map<std::pair<int,int>,ControlShadow> inside,outside;
    auto& cache=inset?inside:outside;
    const auto key=std::make_pair(bounds.getWidth(),bounds.getHeight());
    auto found=cache.find(key);
    if (found==cache.end())
        found=cache.emplace(key,rectangularShadow(bounds.withZeroOrigin(),inset?5:4,inset?0:2,inset)).first;
    const auto& shadow=found->second;
    g.setColour(ink);
    g.drawImage(shadow.image,shadow.bounds+bounds.getPosition().toFloat(),
                juce::RectanglePlacement::stretchToFit,true);
}

inline void paintChoiceShadow(juce::Graphics& g,juce::Rectangle<int> bounds,ChoiceState state,float opacity=1.f)
{
    const auto trigger=bounds.reduced(1);
    if (state!=ChoiceState::open && !trigger.contains(g.getClipBounds()) &&
        g.clipRegionIntersects(bounds.expanded(choiceShadowMargin)))
        paintFieldShadow(g,trigger,juce::Colour(0x88000000).withMultipliedAlpha(opacity),false);
}

inline void paintChoiceBox(juce::Graphics& g,juce::Rectangle<int> bounds,ChoiceState state,
                           float opacity=1.f)
{
    const auto trigger=bounds.toFloat().reduced(1.f);
    const auto face=trigger.reduced(2.f);
    const auto colour=[opacity](juce::uint32 argb){return juce::Colour(argb).withMultipliedAlpha(opacity);};
    g.setColour(colour(0x4d000000));
    g.drawRect(bounds.toFloat(),1.f);

    if (state==ChoiceState::open)
        g.setColour(choiceOpenBorder.withMultipliedAlpha(opacity));
    else {
        const auto hover=state==ChoiceState::hover;
        const auto bottom=colour(hover?0xff5b6878:0xff3e4d60);
        juce::ColourGradient border(colour(hover?0xff7c90a3:0xff657c93),trigger.getTopLeft(),
                                    bottom,trigger.getBottomLeft(),false);
        border.addColour(.55,bottom);
        g.setGradientFill(border);
    }
    g.drawRect(trigger,2.f);

    juce::ColourGradient fill(colour(0xff21364c),face.getTopLeft(),colour(0xff132741),face.getBottomLeft(),false);
    fill.addColour(.52,colour(0xff1a2e46));
    g.setGradientFill(fill);
    g.fillRect(face);
    if (state!=ChoiceState::open)
        paintFieldShadow(g,face.toNearestIntEdges(),colour(0xff06121e),true);
}

inline void paintChoiceFrame(juce::Graphics& g,juce::Rectangle<float> bounds,ChoiceState state,
                             float opacity=1.f,float thickness=2.f)
{
    // The SVG overlays a 37% gradient on a solid stroke in a 50-unit viewBox.
    const auto base=juce::Colour(0xff506072);
    auto light=base.interpolatedWith(juce::Colour(0xffadceee),.37f);
    auto dark=base.interpolatedWith(juce::Colour(0xff202d41),.37f);
    if (state==ChoiceState::hover) {
        light=light.interpolatedWith(juce::Colours::white,.15f);
        dark=dark.interpolatedWith(juce::Colours::white,.15f);
    } else if (state==ChoiceState::open) {
        // The field and popup share the lighter stroke from the open reference.
        light=dark=choiceOpenBorder;
    }
    constexpr float insetFromTop=9.02778f/50.f;
    const juce::Point<float> upper{bounds.getX(),bounds.getY()-bounds.getHeight()*insetFromTop};
    const juce::Point<float> lower{bounds.getX(),bounds.getCentreY()};
    g.setGradientFill({light.withMultipliedAlpha(opacity),upper,
                      dark.withMultipliedAlpha(opacity),lower,false});
    g.drawRect(bounds,thickness);
}

class ChoiceCaption {
public:
    void set(const juce::Font& font,const juce::String& value,float maxWidth)
    {
        if (value==text && maxWidth==availableWidth) return;
        text=value;
        availableWidth=maxWidth;
        baseline=font.getAscent()-font.getHeight()*.5f;
        juce::GlyphArrangement glyphs;
        glyphs.addCurtailedLineOfText(font,value,0.f,0.f,maxWidth,true);
        advance=glyphs.getBoundingBox(0,-1,true).getRight();
        outline.clear();
        glyphs.createPath(outline);
        glow.reset();
        sharp.clear();
    }

    void draw(juce::Graphics& g,juce::Rectangle<float> bounds,juce::Justification alignment,
              juce::Colour ink=choiceInk,float opacity=1.f,ChoiceGlow illumination=ChoiceGlow::normal,
              bool smooth=true) const
    {
        if (outline.isEmpty() || bounds.isEmpty()) return;
        auto x=bounds.getX();
        if (alignment.testFlags(juce::Justification::horizontallyCentred))
            x+=(bounds.getWidth()-advance)*.5f;
        else if (alignment.testFlags(juce::Justification::right))
            x+=bounds.getWidth()-advance;

        juce::Graphics::ScopedSaveState save(g);
        if (!g.reduceClipRegion(bounds.expanded(3.f,0.f).getSmallestIntegerContainer())) return;
        g.addTransform(juce::AffineTransform::translation(x,bounds.getCentreY()+baseline));
        if (illumination!=ChoiceGlow::none) {
            const auto selected=illumination==ChoiceGlow::selection;
            if (!glow || glowStyle!=illumination) {
                glow.emplace(outline,std::vector<TextShadow>{
                    {selected?choiceInk.withAlpha(juce::uint8(0x50)):choiceInk,0.f,0.f,selected?4.f:6.f}});
                glowStyle=illumination;
            }
            glow->draw(g,opacity);
        }
        // Fill the outlines at the current device scale, including fractional zoom.
        g.setColour(ink.withMultipliedAlpha(opacity));
        if (smooth) g.fillPath(outline);
        else sharp.draw(g,[this]{return outline;});
    }

private:
    juce::String text;
    float availableWidth=0.f,baseline=0.f,advance=0.f;
    juce::Path outline;
    mutable std::optional<CaptionGlow> glow;
    mutable ChoiceGlow glowStyle=ChoiceGlow::none;
    SharpGlyphMask sharp;
};

}
