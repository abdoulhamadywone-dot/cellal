// CELLAL — update checker / downloader (GitHub Releases). Everything else in CELLAL works offline.
#pragma once
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>
#include <juce_cryptography/juce_cryptography.h>

// One instance is shared by every CELLAL window in the host (juce::SharedResourcePointer), so
// a download keeps going when the plugin window is closed and several instances do not each
// query GitHub.
class UpdaterCore : private juce::Thread {
public:
    enum class State { Idle, Checking, UpToDate, Available, Downloading, Downloaded, Failed };

    UpdaterCore();
    ~UpdaterCore() override;

    // The plug-in is leaving. True: nothing is running, the object can be deleted. False: a request is
    // still waiting for the network; the object must be left alone, it ends by itself.
    bool leave(int ms) { signalThreadShouldExit(); return waitForThreadToExit(ms); }

    // Asynchronous. `force` bypasses the cached result (used for "Vérifier maintenant").
    void check(bool force);
    // Downloads the installer for this OS and launches it (or opens the release page if
    // there is no installer for this platform).
    void downloadAndInstall();
    void openReleasePage() const;

    // True once per new version and per host session: lets the first plugin window that sees
    // the update pop up the "new version" dialog without nagging on every window opening.
    bool claimNotification();

    struct Info {
        State state = State::Idle;
        juce::String latestVersion, notes, pageUrl, assetUrl, assetName, assetSha256, error;
        float progress = 0.0f;
        juce::File downloadedFile;
    };
    Info getInfo() const;

    static juce::String currentVersion();
    static bool isNewer(const juce::String& candidate, const juce::String& current);

    // persistent settings
    static bool autoCheckEnabled();
    static void setAutoCheckEnabled(bool);

private:
    void run() override;
    void doCheck(bool force);
    void doDownload();
    void setState(State s);
    static std::unique_ptr<juce::PropertiesFile> openSettings();

    enum class Job { None, Check, CheckForced, Download };
    Job job = Job::None;
    juce::int64 lastCheckMs = 0;
    juce::String notifiedVersion;
    mutable juce::CriticalSection lock;
    Info info;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UpdaterCore)
};

// What the plug-in uses. Removing the plug-in must never wait for the Internet (Cubase would freeze), and
// a thread must never be killed (Cubase could stay blocked, invisible, until the computer restarts): if a
// request is still waiting, its object is left behind and ends by itself. The module stays loaded
// (HostSafe.h), so its code is still there.
class Updater {
public:
    using State = UpdaterCore::State;
    using Info = UpdaterCore::Info;
    Updater() : core(new UpdaterCore()) {}
    ~Updater() { if (core->leave(150)) delete core; }
    void check(bool force) { core->check(force); }
    void downloadAndInstall() { core->downloadAndInstall(); }
    void openReleasePage() const { core->openReleasePage(); }
    bool claimNotification() { return core->claimNotification(); }
    Info getInfo() const { return core->getInfo(); }
    static juce::String currentVersion() { return UpdaterCore::currentVersion(); }
    static bool isNewer(const juce::String& a, const juce::String& b) { return UpdaterCore::isNewer(a, b); }
    static bool autoCheckEnabled() { return UpdaterCore::autoCheckEnabled(); }
    static void setAutoCheckEnabled(bool b) { UpdaterCore::setAutoCheckEnabled(b); }
private:
    UpdaterCore* core;
    JUCE_DECLARE_NON_COPYABLE(Updater)
};

