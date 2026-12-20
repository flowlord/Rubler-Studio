#include "Processor.h"

namespace rubler
{
using namespace juce;

class MainWindow final : public DocumentWindow
{
public:
    explicit MainWindow(Processor& p)
        : DocumentWindow("Rubler Studio 2", Colour(0xff19191b), DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(p.createEditor(), true);
        setResizable(true, true);
        setResizeLimits(820, 530, 1800, 1200);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class Player final : public AudioProcessorPlayer
{
public:
    AudioDeviceManager manager;
    void audioDeviceAboutToStart(AudioIODevice* device) override
    {
        AudioProcessorPlayer::audioDeviceAboutToStart(device);
        setMidiOutput(manager.getDefaultMidiOutput());
    }
    void audioDeviceStopped() override
    {
        setMidiOutput(nullptr);
        AudioProcessorPlayer::audioDeviceStopped();
    }
};

class Application final : public JUCEApplication
{
    Processor proc;
    Player player;
    File folder = File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Rubler Studio 2");
    File config = folder.getChildFile("devices.xml"), profile = folder.getChildFile("last.rubler");
    std::unique_ptr<MainWindow> window;
    Component::SafePointer<DialogWindow> dialog;

    void settings()
    {
        if (dialog != nullptr) { dialog->toFront(true); return; }
        DialogWindow::LaunchOptions opt;
        auto* selector = new AudioDeviceSelectorComponent(player.manager, 0, 2, 1, 2, false, true, false, false);
        selector->setSize(500, 500);
        opt.content.setOwned(selector);
        opt.dialogTitle = "Microphone, audio & MIDI";
        opt.dialogBackgroundColour = Colour(0xff29292d);
        opt.useNativeTitleBar = true;
        opt.componentToCentreAround = window.get();
        dialog = opt.launchAsync();
    }
public:
    const String getApplicationName() override { return "Rubler Studio 2"; }
    const String getApplicationVersion() override { return "2.0.0"; }
    bool moreThanOneInstanceAllowed() override { return false; }
    void initialise(const String&) override
    {
        folder.createDirectory();
        MemoryBlock data;
        if (profile.getSize() < 64 * 1024 * 1024 && profile.loadFileAsData(data))
            proc.restore(data.getData(), int(data.getSize()));
        proc.devicePanel = [this] { settings(); };
        window = std::make_unique<MainWindow>(proc);
        auto start = [this](bool mic)
        {
            auto device = XmlDocument::parse(config);
            auto error = player.manager.initialise(mic ? 1 : 0, 2, device.get(), true);
            if (error.isNotEmpty())
            {
                player.manager.initialise(0, 2, nullptr, true);
                AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "Audio device",
                    error + "\nSelect your microphone under Devices.");
            }
            player.setProcessor(&proc);
            player.manager.addAudioCallback(&player);
            if (!device || !mic) settings();
        };
        if (RuntimePermissions::isRequired(RuntimePermissions::recordAudio)
            && !RuntimePermissions::isGranted(RuntimePermissions::recordAudio))
            RuntimePermissions::request(RuntimePermissions::recordAudio, start);
        else start(true);
    }
    void shutdown() override
    {
        if (dialog) delete dialog.getComponent();
        window.reset();
        if (auto xml = player.manager.createStateXml()) xml->writeTo(config);
        if (auto* midi = player.manager.getDefaultMidiOutput())
            for (int ch = 1; ch <= 16; ++ch) midi->sendMessageNow(MidiMessage::allNotesOff(ch));
        player.manager.removeAudioCallback(&player);
        player.setProcessor(nullptr);
        player.manager.closeAudioDevice();
        MemoryBlock data;
        proc.getStateInformation(data);
        profile.replaceWithData(data.getData(), data.getSize());
    }
    void systemRequestedQuit() override { quit(); }
};
} // namespace rubler

JUCE_CREATE_APPLICATION_DEFINE(rubler::Application)
