/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* The editor: DAUERWELLE's panel laid out as the original drum machine - the volume, the display with its keys, the
 * transport (A, B, FILL, REC, STOP, PLAY) and the twelve pads - and what the original lacks: the selected pad's
 * LEVEL PAN TUNE DECAY GATE, GATE '81 (the gated reverb), TAPE (wow, flutter, drive, punch). SEQ turns the lower
 * panel into a step grid with every pad's mixer, SOUND into the selected pad's sound list and shape. Drawn in units (1500 x 960), scaled to the window. */
#pragma once
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "TipsText.h"
#include "ManualText.h"
#include "Welcome.h"
#include "ui/DwUi.h"
#include "SwtdPicture.h"

class DauerwellePanel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    static constexpr int W = 1500, H = 960;
    explicit DauerwellePanel(DauerwelleProcessor &);
    ~DauerwellePanel() override;
    void paint(juce::Graphics &) override;
    void resized() override;

    DauerwelleProcessor &proc;
    juce::RangedAudioParameter *param(int i) const;
    std::vector<szoom::Section> zoomSections();

    void touch(int param);                   /* a control in hand: its value on the display */
    void say(const juce::String &a, const juce::String &b);   /* a message on the display, for a moment */
    void kitMenu();
    void soundMenu(int pad, juce::Component *near);
    void stepParam(int prm, int d);
    void selectPad(int pad);
    void setView(int v);                     /* 0 PANEL, 1 SEQ, 2 SOUND */
    void pollAll();
    void copyPattern();
    void undo(bool redo);
    void erase(bool whole);
    void loadSampleFor(int pad);
    int view = 0;
    int page = 0;                            /* STUDIO: steps 1-32 or 33-64 */
    int shownParam = -1;
    double shownAt = -10.0;
    juce::String msg[2];

    bool isInterestedInFileDrag(const juce::StringArray &files) override;
    void filesDropped(const juce::StringArray &files, int x, int y) override;

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };

private:
    void timerCallback() override;
    void build();
    void renderBackground(juce::Graphics &, int pageView);
    juce::Image bg[3];
    float bgScale[3] = {0.0f, 0.0f, 0.0f};
    double lastResize = 0.0;
    int knobGen = -1;
    std::vector<std::unique_ptr<juce::Component>> mainParts, studioParts, soundParts, commonParts;
    std::vector<Live *> live;
    template <class T, class... A> T *add(std::vector<std::unique_ptr<juce::Component>> &into, A &&...a);
    void saveDialog();
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;
};

class DauerwelleEditor : public juce::AudioProcessorEditor
{
public:
    explicit DauerwelleEditor(DauerwelleProcessor &);
    void resized() override;
    bool keyPressed(const juce::KeyPress &k) override { return proc.history.key(k); }
    void setScaleFactor(float newScale) override;
    bool sized = false;

private:
    DauerwelleProcessor &proc;
    juce::SharedResourcePointer<sui::Resources> resources;   // (before the panel: let go after it)
    DauerwellePanel panel;
    szoom::Driver zoom{*this, panel, (float)DauerwellePanel::W, (float)DauerwellePanel::H, sui::col::glow, sui::col::print, nullptr};
    swtd::Tips tips{this, "dauerwelle", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"dauerwelle"};
    std::unique_ptr<welcome::Card> welcomeCard;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DauerwelleEditor)
};
