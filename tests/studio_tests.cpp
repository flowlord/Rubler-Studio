#include "Processor.h"
#include <iostream>
#include <cstdlib>
using namespace juce;
#define REQUIRE(x) do { if (!(x)) { std::cerr << "FAIL " << __LINE__ << " " << #x << std::endl; std::exit(1); } } while (0)

static void melody(AudioProcessor& processor, int rate, int block)
{
    processor.setRateAndBufferSizeDetails(rate, block);
    processor.prepareToPlay(rate, block);
    AudioBuffer<float> buffer(2, block);
    MidiBuffer midi;
    for (int target : {48, 60, 64, 67, 69})
    {
        int on = 0, off = 0;
        float peak = 0;
        double phase = 0;
        for (int pos = 0; pos < rate / 2; pos += block)
        {
            buffer.clear();
            midi.clear();
            for (int j = 0; j < block; ++j)
            {
                double t = (pos + j) / double(rate);
                double freq = 440 * std::exp2((target - 69 + 0.14 * std::sin(31.4*t))/12.);
                phase += 6.28318530718 * freq / rate;
                double env = std::clamp(std::min((t-0.04)*60, (0.32-t)*50),0.,1.);
                float x = float(env * (0.13*std::sin(phase)+0.075*std::sin(2*phase)+0.04*std::sin(3*phase)));
                buffer.setSample(0,j,x);
            }
            processor.processBlock(buffer,midi);
            peak = std::max(peak,buffer.getMagnitude(1,0,block));
            for (auto event : midi)
            {
                auto m = event.getMessage();
                REQUIRE(event.samplePosition >= 0 && event.samplePosition < block);
                if (!m.isNoteOnOrOff()) continue;
                std::cout << rate << " / " << block << " note " << m.getNoteNumber() << (m.isNoteOn() ? " on " : " off ") << pos+event.samplePosition << std::endl;
                REQUIRE(m.getNoteNumber()==target && m.getChannel()==1);
                if (m.isNoteOn()) { REQUIRE(!off && m.getVelocity()>0); ++on; }
                else { REQUIRE(on==1); ++off; }
            }
        }
        REQUIRE(on==1 && off==1 && peak>0.005f);
    }
    processor.releaseResources();
}
int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    rubler::Processor p;
    p.capture = 1;
    melody(p,48000,128);
    auto take = p.copyTake();
    REQUIRE(take.sequence(true,0).getNumEvents()==10);
    TemporaryFile tmp(".mid");
    REQUIRE(take.write(tmp.getFile(),true,0.25));
    FileInputStream stream(tmp.getFile());
    MidiFile file;
    REQUIRE(file.readFrom(stream) && file.getNumTracks()==1);
    int ons=0, offs=0;
    for (auto* e : *file.getTrack(0))
    {
        if (e->message.isNoteOn()) ++ons;
        if (e->message.isNoteOff()) ++offs;
    }
    REQUIRE(ons==5 && offs==5);
    p.set("gate",-54);
    MemoryBlock state;
    p.getStateInformation(state);
    p.set("gate",-31);
    REQUIRE(p.restore(state.getData(),int(state.getSize())) && p.value("gate")==-54);
    REQUIRE(!p.restore("invalid",7));
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditorAndMakeActive());
    REQUIRE(editor && editor->getWidth()>700);
    auto img=editor->createComponentSnapshot(editor->getLocalBounds());
    REQUIRE(img.isValid());
    FileOutputStream out(File::getCurrentWorkingDirectory().getChildFile("Rubler.png"));
    out.setPosition(0); out.truncate();
    REQUIRE(PNGImageFormat().writeImageToStream(img,out));
    editor.reset();
    REQUIRE(argc==2);
    VST3PluginFormat vst;
    OwnedArray<PluginDescription> desc;
    vst.findAllTypesForFile(desc, String::fromUTF8(argv[1]));
    REQUIRE(desc.size()>=1);
    String error;
    auto loaded=vst.createInstanceFromDescription(*desc[0],48000,128,error);
    if (!loaded) std::cerr << error << std::endl;
    REQUIRE(loaded && loaded->producesMidi());
    melody(*loaded,44100,64);
    melody(*loaded,48000,256);
    melody(*loaded,96000,512);
    std::cout << "Voice to MIDI, note release, sound, MIDI export, state and VST3 host passed\n";
}
