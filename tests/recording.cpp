// Feed a 48 kHz mono float stream to the compiled plugin, without a sound card.
#include <juce_audio_utils/juce_audio_utils.h>
#include <fstream>
#include <iostream>
using namespace juce;
int main(int argc, char** argv)
{
    if (argc != 3 && argc != 4) return 1;
    ScopedJuceInitialiser_GUI gui;
    VST3PluginFormat vst;
    OwnedArray<PluginDescription> desc;
    vst.findAllTypesForFile(desc,String::fromUTF8(argv[1]));
    if (desc.isEmpty()) return 2;
    auto p = vst.createInstanceFromDescription(*desc[0],48000,128);
    if (!p) return 3;
    std::ifstream input(argv[2],std::ios::binary);
    if (!input) return 4;
    p->prepareToPlay(48000,128);
    const bool scale = argc == 4 && String(argv[3]) == "--c-major";
    if (scale)
        for (auto* param : p->getParameters())
        {
            if (param->getName(64) == "Scale") param->setValueNotifyingHost(1.f/14.f);
            if (param->getName(64) == "Stickiness") param->setValueNotifyingHost(0.60f);
        }
    const int expected[] = {48,50,52,53,55,57,59,60};
    AudioBuffer<float> buf(2,128);
    MidiBuffer midi;
    int tail=200, held=-1, count=0;
    for (int pos=0; input || tail-- > 0; pos+=128)
    {
        buf.clear();
        if (input) input.read(reinterpret_cast<char*>(buf.getWritePointer(0)),128*sizeof(float));
        midi.clear();
        p->processBlock(buf,midi);
        for (auto evt : midi)
        {
            auto m=evt.getMessage();
            if (!m.isNoteOnOrOff()) continue;
            if (m.isNoteOn())
            {
                if (held!=-1) return 5;
                held=m.getNoteNumber(); ++count;
                if (scale && (count>8 || held!=expected[count-1])) return 8;
            }
            else
            {
                if (held!=m.getNoteNumber()) return 6;
                held=-1;
            }
            std::cout << (pos+evt.samplePosition)/48000. << " " << held << "\n";
        }
    }
    p->releaseResources();
    return held==-1 && count>0 && (!scale || count==8) ? 0 : 7;
}
