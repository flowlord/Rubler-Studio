#include "Processor.h"
#include "Style.h"

namespace rubler
{
using namespace juce;
using namespace ui;

class InstrumentWindow final : public DocumentWindow
{
public:
    explicit InstrumentWindow(AudioProcessorEditor* editor)
        : DocumentWindow("Rubler Studio 2   /   Instrument", bg, closeButton)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(editor, true);
        centreWithSize(getWidth(), getHeight());
        setResizable(editor->isResizable(), false);
        setVisible(true);
    }
    void closeButtonPressed() override { setVisible(false); }
};

class Surface final : public Component, private Timer
{
    Processor& proc;
    Skin skin;
    Snapshot data;
    int tab = 0, selectedPad = 0, chordRoot = 0, pulse = 0, calibration = 0, ttl = 0;
    float noise = 0;
    bool clean = true, pressedKey = false, dragging = false;
    String status, profile = "Main profile";
    Take displayTake;
    MidiMessageSequence seq;
    std::array<Suggestion,24> suggestions {};
    std::unique_ptr<FileChooser> chooser;
    std::unique_ptr<InstrumentWindow> external;
    std::vector<std::unique_ptr<Component>> widgets;
    std::vector<std::unique_ptr<State::SliderAttachment>> sliderLinks;
    std::vector<std::unique_ptr<State::ButtonAttachment>> buttonLinks;
    std::vector<std::unique_ptr<State::ComboBoxAttachment>> comboLinks;
    std::array<TextButton*,6> tabs {};
    std::array<TextButton*,8> pads {}, trainPads {};
    std::array<TextButton*,5> keyButtons {};
    std::array<TextButton*,12> roots {};
    std::array<TextButton*,13> intervals {};
    TextButton *arm {}, *test {}, *rec {}, *edit {}, *unload {}, *cal {}, *clear {}, *exportButton {};
    ComboBox *grid {}, *preset {};
    bool hasInstrument = false;
    String loaded, pending;

    int val(String id) const { return int(proc.value(id)); }
    void change(String key, int value) { proc.set(key, float(value)); }
    void notify(String message) { status = message; ttl = 130; }

    template<class T> T* add(int page, R rect)
    {
        auto* w = new T;
        widgets.emplace_back(w);
        w->getProperties().set("page", page);
        w->setBounds(rect);
        addChildComponent(w);
        return w;
    }
    TextButton* button(int page, R r, String title, std::function<void()> fn, Colour colour = edge)
    {
        auto* b = add<TextButton>(page, r);
        b->setButtonText(title); b->onClick = std::move(fn);
        b->setColour(TextButton::buttonColourId, colour);
        b->setColour(TextButton::buttonOnColourId, colour);
        b->setColour(TextButton::textColourOffId, colour.getBrightness() > 0.75f ? bg : white);
        b->setColour(TextButton::textColourOnId, bg);
        return b;
    }
    TextButton* toggle(int page, R r, String title, String key, Colour c)
    {
        auto* b = button(page, r, title, []{}, field);
        b->setClickingTogglesState(true);
        b->setColour(TextButton::buttonOnColourId, c);
        b->setColour(TextButton::textColourOffId, dim);
        buttonLinks.push_back(std::make_unique<State::ButtonAttachment>(proc.state, key, *b));
        return b;
    }
    ComboBox* combo(int page, R r, String id)
    {
        auto* c = add<ComboBox>(page,r);
        auto* param = dynamic_cast<AudioParameterChoice*>(proc.state.getParameter(id));
        if (param) c->addItemList(param->choices, 1);
        comboLinks.push_back(std::make_unique<State::ComboBoxAttachment>(proc.state, id, *c));
        return c;
    }
    Slider* slider(int page, R r, String id, Colour colour = coral, int width = 42)
    {
        auto* s = add<Slider>(page,r);
        s->setSliderStyle(Slider::LinearHorizontal);
        s->setTextBoxStyle(width ? Slider::TextBoxRight : Slider::NoTextBox, false, width, 26);
        s->setColour(Slider::thumbColourId, colour);
        s->setScrollWheelEnabled(false);
        s->setPopupDisplayEnabled(true,false,this);
        if (id.startsWith("cc"))
            s->textFromValueFunction = [](double n) { return n < 0 ? String("Off") : String(int(n)); };
        sliderLinks.push_back(std::make_unique<State::SliderAttachment>(proc.state,id,*s));
        return s;
    }
    void switchTab(int n)
    {
        if (n != 1) proc.learn = -1;
        tab = n;
        for (auto& w : widgets)
        {
            const int page = w->getProperties()["page"];
            w->setVisible(page == -1 || page == tab);
        }
        for (int j = 0; j < 6; ++j)
        {
            auto* b = tabs[size_t(j)];
            b->setColour(TextButton::buttonColourId, j == tab ? panel : bg);
            b->setColour(TextButton::textColourOffId, j == tab ? white : dim);
        }
        if (tab == 5) refreshTake();
        timerCallback();
    }
    void clickPad(int j)
    {
        selectedPad = j;
        if (!data.examples[size_t(j)]) switchTab(1);
        else proc.pad = j;
    }
    void selectTrain(int j)
    {
        proc.learn = -1;
        selectedPad = j;
        timerCallback();
    }
    void setupTop()
    {
        const StringArray titles {"Play","Train","Key","Chords","Assign","Capture"};
        for (int i = 0; i < 6; ++i)
        {
            tabs[size_t(i)] = button(-1,{125+i*156,72,151,41},titles[i],[this,i]{switchTab(i);});
            tabs[size_t(i)]->setComponentID("tab");
        }
        button(-1,{377,17,68,31},"Open",[this]{ profileDialog(false); });
        button(-1,{451,17,66,31},"Save",[this]{ profileDialog(true); });
        test = button(-1,{555,17,114,31},"Test note",[this] { proc.audition = 60; }, coral);
        button(-1,{676,17,81,31},"Panic",[this]
        {
            proc.stop = true; proc.learn = -1; proc.audition = -2; proc.pad = -1;
            notify("Notes stopped");
        });
        button(-1,{1044,17,109,31},proc.devicePanel ? "Devices" : "Input",[this]
        {
            if (proc.devicePanel) proc.devicePanel(); else switchTab(4);
        });
        preset = combo(-1,{366,694,125,32},"preset");
        button(-1,{502,694,104,32},"Load VST3",[this]{ instrumentDialog(); });
        edit = button(-1,{612,694,61,32},"Edit",[this]{ openEditor(); });
        unload = button(-1,{679,694,39,32},"X",[this]
        {
            external.reset(); proc.unloadInstrument(); notify("Internal sound active");
        });
        toggle(-1,{744,694,86,32},"Audio","audio",mint);
        toggle(-1,{836,694,93,32},"MIDI out","midi",mint);
        slider(-1,{997,694,153,32},"level", mint);
    }
    void setupPlay()
    {
        toggle(0,{51,141,96,32},"Triggers","triggers",aqua);
        slider(0,{237,141,93,32},"sensitivity",aqua,0);
        toggle(0,{381,141,81,32},"Pitch","pitch",coral);
        slider(0,{702,141,145,32},"gain",coral);
        slider(0,{953,141,175,32},"stick",coral);
        for (int j = 0; j < 8; ++j)
        {
            pads[size_t(j)] = button(0, {52+(j%2)*144,207+(j/2)*104,132,91},"+",[this,j]{clickPad(j);},field);
            trainPads[size_t(j)] = button(1, {56+(j%2)*149,219+(j/2)*96,136,82},"",[this,j]{selectTrain(j);},field);
            slider(1,{599,419,390,34},"pad"+String(j),aqua);
            widgets.back()->getProperties().set("pad",j);
        }
        button(0,{52,633,276,39},"Train a sound",[this]{ switchTab(1); });
        combo(0,{380,550,120,33},"bend");
        combo(0,{545,550,67,33},"root");
        combo(0,{617,550,150,33},"scale");
        combo(0,{830,550,137,33},"harmony");
        slider(0,{1006,550,126,33},"octave");
        arm = button(1,{476,308,194,44},"Start training",[this]
        {
            if (proc.learn >= 0) proc.learn = -1;
            else { proc.learn = selectedPad; change("triggers",1); }
        },aqua);
        button(1,{680,308,145,44},"Play pad",[this]{ proc.pad = selectedPad; });
        clear = button(1,{835,308,154,44},"Reset sound",[this]
        {
            proc.learn = -1; proc.clearPad = selectedPad;
        });
        slider(1,{599,472,390,34},"sensitivity",aqua);
        slider(1,{599,525,390,34},"drumChannel",aqua);
        toggle(1,{476,599,144,36},"Triggers","triggers",aqua);
        toggle(1,{632,599,144,36},"Pitch","pitch",coral);
    }
    void setupHarmony()
    {
        combo(2,{60,218,82,36},"root");
        combo(2,{148,218,186,36},"scale");
        button(2,{60,446,273,39},"Keep sung notes",[this]
        {
            int bits = 0;
            for (int j = 0; j < 12; ++j) if (data.histogram[size_t(j)] >= 8) bits |= 1 << j;
            if (bits) { change("mask",bits); change("scale",customScale); }
            else notify("Sing a few notes first");
        },lilac);
        button(2,{60,495,273,39},"Reset analysis",[this]{ proc.clearKey = true; });
        button(2,{60,544,273,39},"Chromatic",[this]{ change("scale",0); });
        for (int j = 0; j < 5; ++j)
            keyButtons[size_t(j)] = button(2,{829,228+j*68,284,54},"",[this,j]
            {
                auto k = suggestions[size_t(j)];
                change("root",k.root); change("scale",k.scale); proc.audition = 60+k.root;
            },field);
        combo(3,{60,224,269,37},"harmony");
        slider(3,{161,288,170,32},"inversion",lilac);
        toggle(3,{60,351,126,34},"Spread","open",lilac);
        toggle(3,{193,351,136,34},"Fixed root","fixed",lilac);
        toggle(3,{60,396,269,34},"Separate melody","separate",lilac);
        slider(3,{164,459,167,32},"channel",coral);
        slider(3,{164,503,167,32},"chordChannel",lilac);
        for (int j = 0; j < 12; ++j)
            roots[size_t(j)] = button(3,{416 + j*58,240,51,43},names[j],[this,j]{ chordRoot=j; timerCallback(); });
        for (int j = 0; j <= 12; ++j)
            intervals[size_t(j)] = button(3,{416 + j*53,357,47,45},String(j),[this,j]
            {
                auto id = "voice"+String(chordRoot);
                const int next = val(id) ^ (1 << j);
                int count = 0;
                for (int bit = 0; bit <= 12; ++bit) count += (next >> bit) & 1;
                if (count < 1 || count > 6) { notify("Choose one to six tones"); return; }
                change(id,next); change("harmony",customChord); timerCallback();
            });
        button(3,{416,468,159,38},"Major",[this]{ setVoicing(0x91); });
        button(3,{584,468,159,38},"Minor",[this]{ setVoicing(0x89); });
        button(3,{752,468,159,38},"Seventh",[this]{ setVoicing(0x491); });
        button(3,{920,468,181,38},"Play chord",[this]{ proc.audition = 60 + chordRoot; }, lilac);
    }
    void setVoicing(int bits)
    {
        change("voice"+String(chordRoot),bits); change("harmony",customChord); timerCallback();
    }
    void setupAssign()
    {
        combo(4,{170,218,183,33},"source");
        slider(4,{168,263,187,32},"gain");
        slider(4,{168,308,187,32},"gate");
        cal = button(4,{59,359,294,36},"Measure room noise",[this]
        {
            calibration = 55; noise = 0;
        });
        slider(4,{168,423,187,32},"low");
        slider(4,{168,468,187,32},"high");
        combo(4,{170,520,183,33},"bend");
        slider(4,{168,565,187,32},"range");
        for (int i = 0; i < 4; ++i)
        {
            int y = 247 + i*88;
            auto c = i == 3 ? gold : coral;
            slider(4,{542,y,164,32},"cc"+String(i),c);
            slider(4,{735,y,167,32},"min"+String(i),c);
            slider(4,{931,y,166,32},"max"+String(i),c);
        }
        button(4,{457,602,224,35},"Map 1, 74, 71, 11",[this]
        {
            int cc[] = {1,74,71,11};
            for (int j = 0; j < 4; ++j) change("cc"+String(j),cc[j]);
        });
        button(4,{692,602,183,35},"Disable all CC",[this]
        {
            for (int j = 0; j < 4; ++j) change("cc"+String(j),-1);
        });
        slider(4,{972,602,125,34},"channel", coral);
        rec = button(5,{60,213,268,42},"Record",[this]
        {
            proc.capture = data.recording ? 2 : 1;
        },coral);
        button(5,{60,265,268,37},"Clear take",[this]{ proc.capture = 3; });
        if (!proc.devicePanel) toggle(5,{60,320,268,36},"Follow DAW transport","sync",lilac);
        else slider(5,{143,320,185,36},"tempo",lilac);
        grid = add<ComboBox>(5,{159,403,169,33});
        grid->addItemList({"As sung","1/8","1/16","1/32"},1);
        grid->setSelectedId(1,dontSendNotification);
        grid->onChange = [this]{ refreshTake(); };
        auto* filter = button(5,{60,453,268,35},"Remove notes under 38 ms",[this]
        {
            clean = !clean; refreshTake();
        });
        filter->setColour(TextButton::buttonOnColourId, lilac);
        filter->setClickingTogglesState(true); filter->setToggleState(true,dontSendNotification);
        exportButton = button(5,{60,566,268,43},"Save MIDI",[this]{ exportMidi(); },aqua);
    }

    double quantise() const
    {
        const double steps[] = {0,0.5,0.25,0.125};
        return steps[std::clamp(grid->getSelectedId()-1,0,3)];
    }
    void refreshTake()
    {
        displayTake = proc.copyTake();
        seq = displayTake.sequence(clean, quantise());
        repaint();
    }
    void profileDialog(bool save)
    {
        chooser = std::make_unique<FileChooser>(save ? "Save profile" : "Open profile",
            File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(profile + ".rubler"),"*.rubler");
        int flags = save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                         : FileBrowserComponent::openMode;
        chooser->launchAsync(flags | FileBrowserComponent::canSelectFiles,
            [safe=Component::SafePointer<Surface>(this),save](const FileChooser& ch)
        {
            if (!safe || ch.getResult() == File()) return;
            auto path = ch.getResult().withFileExtension("rubler");
            MemoryBlock bytes;
            bool ok = false;
            if (save)
            {
                safe->proc.getStateInformation(bytes);
                ok = bytes.getSize() > 0 && path.replaceWithData(bytes.getData(), bytes.getSize());
            }
            else if (path.getSize() <= 64 * 1024 * 1024 && path.loadFileAsData(bytes))
            {
                safe->external.reset();
                ok = safe->proc.restore(bytes.getData(), int(bytes.getSize()));
            }
            if (ok) safe->profile = path.getFileNameWithoutExtension();
            safe->notify(ok ? (save ? "Profile saved" : "Profile loaded") : "Profile error");
        });
    }
    void instrumentDialog()
    {
        auto folder = File::getSpecialLocation(File::globalApplicationsDirectory).getChildFile("Common Files/VST3");
        chooser = std::make_unique<FileChooser>("Select an installed VST3 instrument",folder,"*.vst3");
        chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                             | FileBrowserComponent::canSelectDirectories,
            [safe=Component::SafePointer<Surface>(this)](const FileChooser& ch)
        {
            if (!safe || ch.getResult() == File()) return;
            safe->external.reset();
            String error;
            if (safe->proc.loadInstrument(ch.getResult(),error))
            {
                safe->change("audio",1);
                safe->timerCallback();
                safe->notify("Instrument loaded");
                safe->openEditor();
            }
            else AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"Instrument",error);
        });
    }
    void openEditor()
    {
        if (external) { external->setVisible(true); external->toFront(true); return; }
        if (auto* editor = proc.instrumentEditor()) external = std::make_unique<InstrumentWindow>(editor);
    }
    void exportMidi()
    {
        refreshTake();
        if (!seq.getNumEvents()) { notify("Record a melody first"); return; }
        chooser = std::make_unique<FileChooser>("Export MIDI", File::getSpecialLocation(File::userDocumentsDirectory)
            .getChildFile("Rubler take.mid"),"*.mid");
        chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                             | FileBrowserComponent::canSelectFiles,
            [safe=Component::SafePointer<Surface>(this)](const FileChooser& ch)
        {
            if (!safe || ch.getResult() == File()) return;
            const auto path = ch.getResult().withFileExtension("mid");
            safe->notify(safe->displayTake.write(path, safe->clean, safe->quantise()) ? "MIDI saved" : "Export failed");
        });
    }
    void timerCallback() override
    {
        auto last = data;
        data = proc.snapshot();
        if (ttl > 0) --ttl;
        if (pulse > 0) --pulse;
        if (data.hitSerial != last.hitSerial) pulse = 6;
        loaded = proc.instrumentName();
        pending = proc.rememberedName();
        hasInstrument = loaded.isNotEmpty();
        preset->setVisible(!hasInstrument);
        edit->setEnabled(hasInstrument);
        unload->setEnabled(hasInstrument || pending.isNotEmpty());
        if (calibration > 0)
        {
            noise = std::max(noise,data.rms);
            if (--calibration == 0)
            {
                if (noise <= 0.000001f) notify("No microphone signal");
                else
                {
                    int db = std::clamp(int(Decibels::gainToDecibels(noise)) + 8, -70, -18);
                    change("gate",db); notify("Noise gate set to " + String(db) + " dB");
                }
            }
        }
        cal->setButtonText(calibration ? "Stay quiet..." : "Measure room noise");
        if (tab == 0 || tab == 1)
        {
            for (int j = 0; j < 8; ++j)
            {
                auto k = size_t(j);
                const auto hits = data.examples[k];
                auto* b = tab ? trainPads[k] : pads[k];
                const auto padName = note(val("pad"+String(j)));
                const bool highlight = (pulse && data.hit == j) || (tab && selectedPad == j);
                b->setButtonText(tab ? String(j+1) + "    " + padName + "    (" + String(hits) + ")"
                                     : hits ? String(j+1) + "     " + padName : "+");
                b->setColour(TextButton::buttonColourId, highlight ? aqua : hits ? Colour(0xff244541) : field);
                b->setColour(TextButton::textColourOffId, highlight ? field : hits ? aqua : dim);
            }
            arm->setButtonText(proc.learn >= 0 ? "Stop training" : "Start training");
            for (auto& w : widgets)
                if (w->getProperties().contains("pad"))
                    w->setVisible(tab == 1 && int(w->getProperties()["pad"]) == selectedPad);
        }
        if (tab == 2)
        {
            suggestions = suggest(data.histogram);
            const bool any = *std::max_element(data.histogram.begin(),data.histogram.end()) >= 8;
            for (size_t j = 0; j < keyButtons.size(); ++j)
            {
                auto k = suggestions[j];
                keyButtons[j]->setEnabled(any);
                keyButtons[j]->setButtonText(any ? String(names[k.root]) + "   " + scales[k.scale] : "...");
            }
        }
        if (tab == 3)
        {
            auto mark = [](TextButton* b, bool selected)
            {
                b->setColour(TextButton::buttonColourId, selected ? lilac : field);
                b->setColour(TextButton::textColourOffId, selected ? field : white);
            };
            for (int j = 0; j < 12; ++j) mark(roots[size_t(j)], j == chordRoot);
            for (int j = 0; j <= 12; ++j) mark(intervals[size_t(j)], (val("voice"+String(chordRoot)) & (1 << j)) != 0);
        }
        if (tab == 5)
        {
            rec->setButtonText(data.recording ? "Stop" : "Record new take");
            if (last.recording != data.recording || (!data.recording && last.events != data.events)) refreshTake();
            exportButton->setEnabled(!data.recording && seq.getNumEvents() > 0);
        }
        repaint();
    }
    void paintTop(Graphics& g)
    {
        g.fillAll(bg);
        box(g,{18,top,1144,573},panel,16);
        g.setColour(coral);
        g.drawEllipse(29,15,34,34,2);
        Path logo;
        logo.startNewSubPath(35,33);
        logo.cubicTo(39,33,40,18,44,31);
        logo.cubicTo(48,48,50,24,56,31);
        g.strokePath(logo,PathStrokeType(2.4f,PathStrokeType::curved,PathStrokeType::rounded));
        text(g,"Rubler Studio",{74,12,153,39},23,white,true);
        text(g,"2",{218,11,26,41},22,coral,true);
        line(g,247,20,247,44);
        label(g,profile,263,17,110,dim,15);
        label(g,"MIC",785,17,38,dim,14);
        box(g,{824,28,133,8},field,4);
        const auto level = std::clamp(Decibels::gainToDecibels(data.rms,-72.f),-72.f,0.f);
        box(g,{824,28,int((level+72)*133/72),8},level > -2 ? coral : aqua,4);
        int threshold = 824 + int(std::max(0,val("gate")+72) * 133 / 72.);
        g.setColour(white); g.drawVerticalLine(threshold,25,39);
        label(g, level <= -72 ? "< -72 dB" : String(int(level))+" dB",968,17,73,dim,14);
        String info;
        if (ttl) info = status;
        else if (pending.isNotEmpty()) info = "Reload " + pending + " to restore its preset";
        else if (data.recording) info = "Recording    " + String(data.beats,1) + " beats";
        else if (data.note >= 0) info = note(data.note) + "    /    " + String(data.sent) + " notes sent";
        else if (data.rms < 0.000001f) info = proc.devicePanel ? "Select your mic in Devices" : "Select your mic on this mixer insert";
        else if (level < val("gate")) info = "Listening    /    below gate";
        else info = "Listening    /    sing one steady note";
        dot(g,36,710,data.recording ? coral : data.peak > 0.002f ? mint : dim,4.5f);
        label(g,info,50,695,305,white,15);
        if (hasInstrument) label(g,loaded,367,695,128,lilac);
        label(g,"Level",946,695,50);
    }
    void paintPlay(Graphics& g)
    {
        line(g,355,142,355,663);
        label(g,"Sensitivity",157,142,81);
        label(g,"Input gain",615,142,87);
        label(g,"Stickiness",865,142,90);
        const int mask = maskFor(val("scale"),val("root"),val("mask"));
        wheel(g,564,361,165,mask,data.note,data.pitch,data.histogram,false);
        const int x = 952, y = 358;
        Path diamond;
        diamond.addRoundedRectangle(-125,-125,250,250,53);
        g.setColour(Colour(0xff232327));
        g.fillPath(diamond,AffineTransform::rotation(MathConstants<float>::pi*0.25f).translated(float(x),float(y)));
        int dx[] = {0,-103,103,0}, dy[] = {-102,0,0,102};
        for (int i = 0; i < 4; ++i)
            dial(g,x+dx[i],y+dy[i],data.shape[size_t(i)],i,val("cc"+String(i))>=0);
        g.setColour(coral); g.drawEllipse(940,347,24,22,2);
        g.drawLine(940,372,958,368,2);
        label(g,"Key",510,551,34);
        label(g,"Chord",778,551,50);
        label(g,"Oct",975,551,33);
        eachKey([&](int n, Rectangle<float> r)
        {
            const bool allowed = mask & (1 << pc(n));
            g.setColour(data.held[size_t(n)] ? coral : black(n) ? Colour(0xff16161a)
                                                               : allowed ? Colour(0xffd5d4db) : Colour(0xff82828b));
            g.fillRoundedRectangle(r,3);
            if (pc(n)==0) text(g,note(n),r.toNearestInt().removeFromBottom(19),12,field,true,Justification::centred);
        });
    }
    void paintTrain(Graphics& g)
    {
        line(g,378,153,378,640);
        text(g,"Triggers",{56,152,290,38},24,aqua,true);
        text(g,"Train sound " + String(selectedPad+1),{476,161,500,40},27,white,true);
        label(g,"Repeat a short sound like ‘boom’, ‘tss’ or ‘ka’ at least five times.",476,214,613,white,18);
        label(g,String(data.examples[size_t(selectedPad)]) + " examples recorded",476,255,503,aqua,18);
        label(g,"MIDI note",476,421,120);
        label(g,"Sensitivity",476,473,120);
        label(g,"MIDI channel",476,527,120);
        label(g,"Each pad remembers one sound.",56,606,300);
    }
    void paintKey(Graphics& g)
    {
        line(g,365,160,365,633); line(g,791,160,791,633);
        text(g,"Current key",{60,157,256,38},23,lilac,true);
        text(g,"Suggested keys",{829,157,284,38},23,lilac,true);
        label(g,"Sing a melody to see suggestions.",60,305,288,white,16);
        label(g,"Click a segment to include",60,344,280);
        label(g,"or exclude that note.",60,370,280);
        wheel(g,578,398,177,maskFor(val("scale"),val("root"),val("mask")),data.note,data.pitch,data.histogram,true);
        text(g,"The outer lines show the notes you sang.",{370,600,413,31},15,dim,false,Justification::centred);
        label(g,"Select a key to apply it and hear its root.",829,602,312);
    }
    void paintChords(Graphics& g)
    {
        line(g,370,159,370,639);
        text(g,"Chord preset",{60,158,277,40},23,lilac,true);
        label(g,"Inversion",60,288,93);
        label(g,"Pitch ch.",60,459,98);
        label(g,"Chord ch.",60,503,98);
        text(g,"Custom voicing",{416,159,440,40},23,lilac,true);
        label(g,"Choose the sung note",416,204,372);
        label(g,"Select up to six intervals in semitones",416,316,492);
        label(g,"The custom chord is stored for this note in every octave.",416,420,692);
        const int n = 60 + chordRoot;
        auto ch = makeChord(n,val("harmony"),maskFor(val("scale"),val("root"),val("mask")),
                            val("inversion"),val("open")!=0,val("voice"+String(chordRoot)));
        String tones;
        for (int i = 0; i < ch.count; ++i) tones += note(ch.notes[size_t(i)]) + "    ";
        text(g,tones,{416,539,630,58},32,white,true);
    }
    void paintAssign(Graphics& g)
    {
        line(g,397,155,397,639);
        text(g,"Microphone",{59,157,258,37},23,coral,true);
        text(g,"Vowel & envelope controls",{457,157,493,37},23,coral,true);
        label(g,"Input",60,220,101); label(g,"Gain (dB)",60,264,103); label(g,"Gate (dB)",60,309,103);
        label(g,"Low note",60,424,103); label(g,"High note",60,469,103);
        label(g,"Pitch bend",60,521,103); label(g,"Range",60,566,103);
        label(g,"Controller",545,204,165); label(g,"Minimum",738,204,165); label(g,"Maximum",934,204,165);
        label(g,"Channel",894,604,83);
        for (int j = 0; j < 4; ++j)
            dial(g,480,263+j*88,data.shape[size_t(j)],j,val("cc"+String(j))>=0,34);
    }

    inline static const R roll {388,221,737,358};
    void paintCapture(Graphics& g)
    {
        line(g,355,152,355,641);
        text(g,"MIDI capture",{60,152,266,38},24,aqua,true);
        if (proc.devicePanel) label(g,"Tempo",60,321,76);
        label(g,"Quantise",60,405,88);
        auto title = data.full ? String("Take full") : data.recording ? String("Recording") : String("Piano roll");
        text(g,title,{388,152,345,38},23,data.recording ? coral : white,true);
        text(g,String(data.beats,1) + " beats     " + String(data.bpm,1) + " BPM",{703,152,421,38},
            17,lilac,true,Justification::centredRight);
        box(g,roll,field,9);
        auto inside = roll.reduced(12);
        for (int j = 1; j < 16; ++j)
        {
            int x = inside.getX() + inside.getWidth() * j / 16;
            line(g,x,inside.getY(),x,inside.getBottom());
        }
        if (data.recording)
            text(g,String(data.events) + " events",{419,372,682,42},24,coral,true,Justification::centred);
        else if (!seq.getNumEvents())
            text(g,"Record a take to see the notes here.",{419,372,682,42},19,dim,false,Justification::centred);
        else
        {
            const double end = std::max(seq.getEndTime(),960.);
            int low = 127, high = 0;
            for (auto* e : seq) if (e->message.isNoteOn())
            {
                low = std::min(low,e->message.getNoteNumber());
                high = std::max(high,e->message.getNoteNumber());
            }
            const auto h = inside.getHeight() / float(std::max(16,high-low+5));
            for (auto* e : seq)
            {
                if (!e->message.isNoteOn() || !e->noteOffObject) continue;
                float x = float(e->message.getTimeStamp() * inside.getWidth() / end);
                float x2 = float(e->noteOffObject->message.getTimeStamp() * inside.getWidth() / end);
                int y = int(inside.getCentreY() - h*(e->message.getNoteNumber() - (high+low)*0.5));
                box(g,{inside.getX()+int(x),y,std::max(2,int(x2-x)-1),std::max(2,int(h)-2)},
                    e->message.getChannel() == val("drumChannel") ? aqua : coral,2);
            }
        }
        label(g,"Drag the piano roll into your DAW, or save a MIDI file.",388,597,723,white,16);
    }
    void paint(Graphics& g) override
    {
        paintTop(g);
        switch (tab)
        {
            case 0: paintPlay(g); break;
            case 1: paintTrain(g); break;
            case 2: paintKey(g); break;
            case 3: paintChords(g); break;
            case 4: paintAssign(g); break;
            case 5: paintCapture(g); break;
        }
    }
    void mouseDown(const MouseEvent& e) override
    {
        dragging = false;
        if (tab == 0 && keyboard.contains(e.getPosition()))
        {
            int key = -1;
            eachKey([&](int n, Rectangle<float> r){ if (r.contains(e.position)) key = n; });
            if (key >= 0) { pressedKey = true; proc.audition = key; }
        }
        if (tab == 0 && R(782,188,340,344).contains(e.getPosition())) switchTab(4);
        if (tab == 2)
        {
            const auto dx = e.position.x - 578, dy = e.position.y - 398;
            const auto rad = std::sqrt(dx*dx+dy*dy);
            if (rad > 120 && rad <= 180)
            {
                int n = pc(int(std::round(std::atan2(dx,-dy)*6/MathConstants<float>::pi)));
                int mask = maskFor(val("scale"),val("root"),val("mask")) ^ (1 << n);
                if (mask) { change("mask",mask); change("scale",customScale); }
            }
        }
    }
    void mouseUp(const MouseEvent&) override
    {
        if (pressedKey) { proc.audition = -1; pressedKey = false; }
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (tab != 5 || data.recording || dragging || !seq.getNumEvents() ||
            !roll.contains(e.getMouseDownPosition()) || e.getDistanceFromDragStart() < 7) return;
        dragging = true;
        auto file = File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("Rubler take",".mid");
        if (!displayTake.write(file,clean,quantise())
            || !DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()},false,this))
            notify("Use Save MIDI to export");
    }
public:
    explicit Surface(Processor& processor) : proc(processor)
    {
        setLookAndFeel(&skin);
        setSize(W,H);
        setupTop(); setupPlay(); setupHarmony(); setupAssign();
        switchTab(0);
        startTimerHz(30);
    }
    ~Surface() override
    {
        stopTimer(); proc.learn = -1;
        if (pressedKey) proc.audition = -1;
        external.reset();
        setLookAndFeel(nullptr);
    }
};

class Editor final : public AudioProcessorEditor
{
    Surface surface;
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p), surface(p)
    {
        addAndMakeVisible(surface);
        setResizable(true,true);
        setResizeLimits(802,503,1888,1184);
        if (auto* c = getConstrainer()) c->setFixedAspectRatio(double(W)/H);
        setSize(W,H);
    }
    void paint(Graphics& g) override { g.fillAll(bg); }
    void resized() override
    {
        surface.setTransform(AffineTransform::scale(getWidth()/float(W),getHeight()/float(H)));
    }
};
AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
} // namespace rubler
