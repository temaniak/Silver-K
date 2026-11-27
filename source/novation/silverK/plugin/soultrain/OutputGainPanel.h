#pragma once

#include "../silverProcessor.h"
#include "SkinArt.h"
#include <functional>

namespace soultrain {

class OutputGainPanel final : public juce::Component {
    using Settings = silverK::Processor::OutputGain;
    static constexpr SoulTrainKnob::Range gainRange{Settings::MinimumDb,Settings::MaximumDb,0,0};

public:
    using OpenPresetMenu = std::function<void(juce::Component&,juce::StringArray,int,std::function<void(int)>)>;

    OutputGainPanel(silverK::Processor& processor,SkinArt& skin,OpenPresetMenu open)
        : processor(processor),skin(skin),
          knobs{{{skin.knob,gainRange,"K-Station Gain"},{skin.knob,gainRange,"KS Gain"}}},
          match(skin),preset(skin) {
        setComponentID("firmwareOutputGain");
        setInterceptsMouseClicks(false,true);
        for (size_t i=0;i<knobs.size();++i) {
            auto& knob=knobs[i];
            knob.setComponentID(i==0?"kOutputGain":"ksOutputGain");
            knob.onValueChange=[this,i]{
                auto settings=this->processor.outputGain();
                if (!settings.match) {
                    settings.manualDb[i]=int8_t(knobs[i].getValue());
                    this->processor.setOutputGain(settings);
                }
                refresh();
            };
            addAndMakeVisible(knob);
        }

        match.setComponentID("matchFirmwareGain");
        match.onClick=[this]{
            auto settings=this->processor.outputGain();
            settings.match=match.getToggleState();
            this->processor.setOutputGain(settings);
            refresh();
        };
        addAndMakeVisible(match);

        preset.setComponentID("firmwareGainPreset");
        preset.setTitle("Loudness match preset");
        preset.onClick=[this,open=std::move(open)]{
            if (!preset.isEnabled()) return;
            open(preset,presetLabels(),int(this->processor.outputGain().balance),[this](int row){
                auto settings=this->processor.outputGain();
                if (!settings.match || !juce::isPositiveAndBelow(row,2)) return;
                settings.balance=Settings::Balance(row);
                this->processor.setOutputGain(settings);
                refresh();
            });
        };
        addAndMakeVisible(preset);
        refresh();
    }

    Settings displayedSettings() const { return displayed.value_or(Settings{}); }

    void refresh() {
        const auto next=processor.outputGain();
        if (displayed && *displayed==next) return;
        const auto previous=displayedSettings();
        displayed=next;
        for (size_t i=0;i<knobs.size();++i) {
            const auto db=next.effectiveDb(i==0);
            knobs[i].setEnabled(!next.match);
            knobs[i].setAlpha(next.match?.7f:1.f);
            knobs[i].setValue(db,juce::dontSendNotification);
            if (db!=previous.effectiveDb(i==0)) repaint(readoutBounds(i));
        }
        match.setToggleState(next.match,juce::dontSendNotification);
        preset.setEnabled(next.match);
        preset.setButtonText(presetLabels()[int(next.balance)]);
        if (next.match!=previous.match)
            repaint(preset.getBounds().expanded(choiceShadowMargin));
    }

    void resized() override {
        for (size_t i=0;i<knobs.size();++i)
            knobs[i].setBounds(knobColumnX(i)-6,32,96,96);
        match.setBounds(0,169,166,44);
        preset.setBounds(16,209,170,setupControlHeight);
    }

    void paint(juce::Graphics& g) override {
        g.setColour(ink);
        g.setFont(skin.font(18.f,700));
        controlText(g,"Output Gain",{4.f,0.f,float(getWidth()-4),24.f},
                    juce::Justification::centredLeft,skin.fontSmoothing());
        g.setFont(skin.font(12.f));
        const auto settings=displayedSettings();
        for (size_t i=0;i<knobs.size();++i) {
            const auto bounds=readoutBounds(i);
            controlText(g,i==0?"k-station gain":"ks gain",bounds.withY(122).withHeight(16).toFloat(),
                        juce::Justification::centred,skin.fontSmoothing());
            controlText(g,decibels(settings.effectiveDb(i==0)),bounds.toFloat(),
                        juce::Justification::centred,skin.fontSmoothing());
        }
        paintChoiceShadow(g,preset.getBounds(),preset.state(preset.isOver()),preset.opacity());
    }

private:
    static inline const juce::Colour ink{0xff101011};

    static const juce::StringArray& presetLabels() {
        static const juce::StringArray labels{juce::String::fromUTF8("K −12 dB / KS 0 dB"),
                                              juce::String::fromUTF8("K −6 dB / KS +6 dB")};
        return labels;
    }

    static juce::String decibels(int value) {
        return (value<0?juce::String::fromUTF8("−"):value>0?juce::String("+"):juce::String{})+
               juce::String(std::abs(value))+" dB";
    }

    static int knobColumnX(size_t i) { return 4+84*int(i); }
    static juce::Rectangle<int> readoutBounds(size_t i) { return {knobColumnX(i),140,84,20}; }

    class MatchButton final : public juce::ToggleButton {
    public:
        explicit MatchButton(SkinArt& skin) : juce::ToggleButton("Match K / KS loudness"),skin(skin) {}

        void paintButton(juce::Graphics& g,bool,bool) override {
            skin.paintIndicator(g,{16.f,16.f,12.f,12.f},getToggleState(),false,1.f);
            g.setColour(ink);
            g.setFont(skin.font(12.f,500));
            controlText(g,getButtonText(),getLocalBounds().toFloat().withTrimmedLeft(35.f),
                        juce::Justification::centredLeft,skin.fontSmoothing());
        }

        bool hitTest(int x,int y) override {
            return getLocalBounds().withTrimmedLeft(16).reduced(0,12).contains(x,y);
        }

    private:
        SkinArt& skin;
    };

    class PresetButton final : public juce::Button {
    public:
        explicit PresetButton(SkinArt& skin) : juce::Button("Loudness match preset"),skin(skin) {}

        ChoiceState state(bool hover) const {
            return choiceState(isEnabled(),bool(getProperties()[choiceMenuOpenProperty]),hover);
        }
        float opacity() const { return isEnabled()?1.f:.75f; }

        void paintButton(juce::Graphics& g,bool hover,bool) override {
            const auto bounds=getLocalBounds();
            paintChoiceBox(g,bounds,state(hover),opacity());
            const auto textBounds=bounds.toFloat().reduced(8.f,0.f);
            caption.set(skin.font(11.f),getButtonText(),textBounds.getWidth());
            caption.draw(g,textBounds,juce::Justification::centred,choiceInk,opacity(),
                         ChoiceGlow::normal,skin.fontSmoothing());
        }

    private:
        SkinArt& skin;
        ChoiceCaption caption;
    };

    silverK::Processor& processor;
    SkinArt& skin;
    std::array<SoulTrainKnob,2> knobs;
    MatchButton match;
    PresetButton preset;
    std::optional<Settings> displayed;
};

}
