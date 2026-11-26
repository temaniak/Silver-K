#pragma once

#include "../silverProcessor.h"
#include "SkinArt.h"

namespace soultrain {

class OutputGainPanel final : public juce::Component {
    using Settings = silverK::Processor::OutputGain;

public:
    OutputGainPanel(silverK::Processor& processor, SkinArt& skin)
        : processor(processor), skin(skin), look(skin) {
        setComponentID("firmwareOutputGain");
        setInterceptsMouseClicks(false,true);
        setLookAndFeel(&look);

        for (size_t i=0;i<sliders.size();++i) {
            auto& slider=sliders[i];
            slider.setName(i==0?"K-Station":"KS");
            slider.setComponentID(i==0?"kOutputGain":"ksOutputGain");
            slider.setSliderStyle(juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
            slider.setRange(Settings::MinimumDb,Settings::MaximumDb,1);
            slider.setDoubleClickReturnValue(true,0);
            slider.textFromValueFunction=[](double value){return decibels(juce::roundToInt(value));};
            slider.onValueChange=[this,i]{
                auto next=this->processor.outputGain();
                if (!next.match) {
                    next.manualDb[i]=int8_t(sliders[i].getValue());
                    this->processor.setOutputGain(next);
                }
                refresh();
            };
            addAndMakeVisible(slider);
        }

        match.setComponentID("matchFirmwareGain");
        match.onClick=[this]{
            auto next=this->processor.outputGain();
            next.match=match.getToggleState();
            this->processor.setOutputGain(next);
            refresh();
        };
        addAndMakeVisible(match);

        for (size_t i=0;i<choices.size();++i) {
            auto& choice=choices[i];
            choice.setButtonText(juce::String::fromUTF8(i==0?"K −12 dB / KS 0 dB":"K −6 dB / KS +6 dB"));
            choice.setComponentID(i==0?"gainBalanceKSReference":"gainBalanceCentered");
            choice.onClick=[this,i]{
                auto next=this->processor.outputGain();
                if (next.match) {
                    next.balance=Settings::Balance(i);
                    this->processor.setOutputGain(next);
                }
                refresh();
            };
            addAndMakeVisible(choice);
        }
        refresh();
    }

    ~OutputGainPanel() override { setLookAndFeel(nullptr); }

    Settings displayedSettings() const { return displayed.value_or(Settings{}); }

    void refresh() {
        const auto next=processor.outputGain();
        if (displayed && *displayed==next) return;
        const auto previous=displayedSettings();
        displayed=next;
        for (size_t i=0;i<sliders.size();++i) {
            const auto db=next.effectiveDb(i==0);
            sliders[i].setEnabled(!next.match);
            sliders[i].setValue(db,juce::dontSendNotification);
            if (db!=previous.effectiveDb(i==0)) repaint(readoutBounds(i));
        }
        match.setToggleState(next.match,juce::dontSendNotification);
        for (size_t i=0;i<choices.size();++i) {
            choices[i].setEnabled(next.match);
            choices[i].setToggleState(next.match && Settings::Balance(i)==next.balance,juce::dontSendNotification);
        }
    }

    void resized() override {
        sliders[0].setBounds(0,81,getWidth(),30);
        sliders[1].setBounds(0,164,getWidth(),30);
        match.setBounds(0,242,getWidth(),27);
        const auto half=(getWidth()-2)/2;
        choices[0].setBounds(0,281,half,36);
        choices[1].setBounds(half+2,281,getWidth()-half-2,36);
    }

    void paint(juce::Graphics& g) override {
        const auto caption=[&](const juce::String& value,juce::Rectangle<float> bounds,
                               float size,int weight,juce::Colour ink,juce::Justification alignment){
            g.setFont(skin.font(size,weight));
            g.setColour(ink);
            controlText(g,value,bounds,alignment,skin.fontSmoothing());
        };
        const juce::Colour ink(0xff101011), scaleInk(0xff445367);
        caption("Output Gain",{0,0,float(getWidth()),24},18,600,ink,juce::Justification::centredLeft);
        const auto settings=displayedSettings();
        for (size_t i=0;i<sliders.size();++i) {
            const auto area=readoutBounds(i);
            caption(i==0?"K-Station":"KS",{0,float(area.getY()),float(area.getX()),float(area.getHeight())},
                    14,500,ink,juce::Justification::centredLeft);
            if (!g.clipRegionIntersects(area)) continue;
            g.setGradientFill({juce::Colour(0xff142438),area.getTopLeft().toFloat(),
                               juce::Colour(0xff26394d),area.getBottomRight().toFloat(),false});
            g.fillRect(area);
            paintChoiceFrame(g,area.toFloat().reduced(1.f),ChoiceState::normal);
            caption(decibels(settings.effectiveDb(i==0)),area.toFloat(),14,600,choiceInk,juce::Justification::centred);
        }
        const juce::Rectangle<float> scale{0,196,float(getWidth()),17};
        caption(decibels(Settings::MinimumDb),scale,12,400,scaleInk,juce::Justification::centredLeft);
        caption("0",scale,12,400,scaleInk,juce::Justification::centred);
        caption(decibels(Settings::MaximumDb),scale,12,400,scaleInk,juce::Justification::centredRight);
        g.setColour(juce::Colour(0x397a8194));
        g.fillRect(0,229,getWidth(),1);
    }

private:
    static juce::String decibels(int value) {
        return (value<0?juce::String::fromUTF8("−"):value>0?juce::String("+"):juce::String{})+
               juce::String(std::abs(value))+" dB";
    }

    juce::Rectangle<int> readoutBounds(size_t i) const { return {getWidth()-75,43+83*int(i),75,32}; }

    class Look final : public juce::LookAndFeel_V4 {
    public:
        explicit Look(SkinArt& skin) : skin(skin) {}

        int getSliderThumbRadius(juce::Slider&) override { return 9; }

        void drawLinearSlider(juce::Graphics& g,int x,int y,int width,int height,float position,
                              float,float,juce::Slider::SliderStyle,juce::Slider& slider) override {
            const float intensity=slider.isEnabled()?1.f:.52f;
            const auto track=juce::Rectangle<float>{float(x),float(y)+float(height)*.5f-4.f,float(width),8.f};
            g.setColour(juce::Colour(0xff26384d).withAlpha(intensity));
            g.fillRect(track);
            g.setColour(juce::Colour(0xff536982).withAlpha(intensity));
            g.drawRect(track,1.f);
            g.setColour(juce::Colour(0xff566780).withAlpha(.65f*intensity));
            g.fillRect(track.getCentreX(),track.getBottom()+3.f,1.f,4.f);

            const juce::Rectangle<float> grip{position-8.f,track.getCentreY()-10.f,16.f,20.f};
            g.setColour(juce::Colour(0x58243043).withMultipliedAlpha(intensity));
            g.fillRect(grip.translated(2.f,2.f));
            g.setGradientFill({juce::Colour(0xffaabacc).withAlpha(intensity),grip.getTopLeft(),
                               juce::Colour(0xff687c94).withAlpha(intensity),grip.getBottomRight(),false});
            g.fillRect(grip);
            g.setColour(juce::Colour(0xff43566e).withAlpha(intensity));
            g.drawRect(grip,1.f);
        }

        void drawToggleButton(juce::Graphics& g,juce::ToggleButton& button,bool hovered,bool pressed) override {
            const juce::Rectangle<float> box{1.f,(float(button.getHeight())-17.f)*.5f,17.f,17.f};
            g.setColour(juce::Colour(0xff23374e));
            g.fillRect(box);
            paintChoiceFrame(g,box,choiceState(button.isEnabled(),pressed,hovered),1.f,1.f);
            if (button.getToggleState()) {
                juce::Path check;
                check.startNewSubPath(box.getX()+4.f,box.getCentreY());
                check.lineTo(box.getX()+7.f,box.getCentreY()+3.f);
                check.lineTo(box.getX()+13.f,box.getCentreY()-4.f);
                g.setColour(choiceInk);
                g.strokePath(check,juce::PathStrokeType(1.7f));
            }
            g.setFont(skin.font(14.f,500));
            g.setColour(juce::Colour(0xff101011));
            controlText(g,button.getButtonText(),button.getLocalBounds().toFloat().withTrimmedLeft(26.f),
                        juce::Justification::centredLeft,skin.fontSmoothing());
        }

        void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,
                                  bool hovered,bool pressed) override {
            paintStandardButton(g,button.getLocalBounds(),highlight(button,hovered,pressed),button.isEnabled()?1.f:.48f);
        }

        void drawButtonText(juce::Graphics& g,juce::TextButton& button,bool hovered,bool pressed) override {
            g.setFont(skin.font(13.5f,500));
            g.setColour(buttonTextColour(highlight(button,hovered,pressed)).withMultipliedAlpha(button.isEnabled()?1.f:.63f));
            controlText(g,button.getButtonText(),button.getLocalBounds().toFloat(),
                        juce::Justification::centred,skin.fontSmoothing());
        }

    private:
        static ButtonHighlight highlight(juce::Button& button,bool hovered,bool pressed) {
            return button.isEnabled()?buttonHighlightFor(button.getToggleState(),hovered,pressed):ButtonHighlight::none;
        }
        SkinArt& skin;
    };

    silverK::Processor& processor;
    SkinArt& skin;
    Look look;
    std::array<juce::Slider,2> sliders;
    juce::ToggleButton match{"Match K / KS loudness"};
    std::array<juce::TextButton,2> choices;
    std::optional<Settings> displayed;
};

}
