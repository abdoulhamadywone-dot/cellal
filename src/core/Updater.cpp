// CELLAL — update checker / downloader (GitHub Releases)
//
// The only thing in CELLAL that uses the Internet. One request: the public "latest release"
// endpoint of the project's GitHub repository; no personal data is sent. The answer is cached for
// one hour. Offline, the check simply fails quietly and CELLAL works normally.
#include "Updater.h"

#ifdef JucePlugin_VersionString
 #define CELLAL_VERSION JucePlugin_VersionString
#else
 #define CELLAL_VERSION "0.0.0"
#endif
#ifndef CELLAL_UPDATE_REPO
#define CELLAL_UPDATE_REPO "abdoulhamadywone-dot/cellal"
#endif

static const char* kApiUrl = "https://api.github.com/repos/" CELLAL_UPDATE_REPO "/releases/latest";
static const char* kReleasesPage = "https://github.com/" CELLAL_UPDATE_REPO "/releases/latest";
static const juce::int64 kCacheMs = 60 * 60 * 1000; // 1 hour

UpdaterCore::UpdaterCore() : juce::Thread("CELLAL updater") {}

UpdaterCore::~UpdaterCore() {}            // only deleted once its thread has ended (leave)

juce::String UpdaterCore::currentVersion() { return CELLAL_VERSION; }

bool UpdaterCore::isNewer(const juce::String& candidate, const juce::String& current) {
    auto parts = [](juce::String v) {
        v = v.trim().trimCharactersAtStart("vV");
        juce::StringArray t = juce::StringArray::fromTokens(v, ".", "");
        std::array<int, 3> n { 0, 0, 0 };
        for (int i = 0; i < 3 && i < t.size(); ++i) n[(size_t) i] = t[i].getIntValue();
        return n;
    };
    auto a = parts(candidate), b = parts(current);
    for (size_t i = 0; i < 3; ++i) {
        if (a[i] != b[i]) return a[i] > b[i];
    }
    return false;
}

std::unique_ptr<juce::PropertiesFile> UpdaterCore::openSettings() {
    juce::PropertiesFile::Options o;
    o.applicationName = "updates";
    o.filenameSuffix = ".xml";
    o.folderName = "Diagnostic Music" + juce::File::getSeparatorString() + "CELLAL";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    return std::make_unique<juce::PropertiesFile>(o);
}

bool UpdaterCore::autoCheckEnabled() {
#if defined(CELLAL_UPDATE_NO_AUTOCHECK) // test builds: never go online by themselves
    return false;
#else
    return openSettings()->getBoolValue("autoCheckUpdates", true);
#endif
}

void UpdaterCore::setAutoCheckEnabled(bool b) {
    auto s = openSettings();
    s->setValue("autoCheckUpdates", b);
    s->saveIfNeeded();
}

UpdaterCore::Info UpdaterCore::getInfo() const {
    const juce::ScopedLock sl(lock);
    return info;
}

void UpdaterCore::setState(State s) {
    const juce::ScopedLock sl(lock);
    info.state = s;
}

void UpdaterCore::check(bool force) {
    if (isThreadRunning()) return;
    const auto st = getInfo().state;
    if (st == State::Downloading) return;
    // automatic checks: once per hour at most for the whole host session
    if (!force && (st == State::UpToDate || st == State::Available || st == State::Downloaded)
        && juce::Time::currentTimeMillis() - lastCheckMs < kCacheMs)
        return;
    lastCheckMs = juce::Time::currentTimeMillis();
    job = force ? Job::CheckForced : Job::Check;
    setState(State::Checking);
    startThread(juce::Thread::Priority::low);
}

void UpdaterCore::downloadAndInstall() {
    auto i = getInfo();
    if (i.state == State::Downloading) return;
    if (i.state == State::Downloaded && i.downloadedFile.existsAsFile()) {
        i.downloadedFile.startAsProcess();
        return;
    }
    if (i.assetUrl.isEmpty()) { openReleasePage(); return; }
    if (isThreadRunning()) return;
    job = Job::Download;
    {
        const juce::ScopedLock sl(lock);
        info.state = State::Downloading;
        info.progress = 0;
    }
    startThread(juce::Thread::Priority::normal);
}

bool UpdaterCore::claimNotification() {
    const juce::ScopedLock sl(lock);
    if (info.state != State::Available || info.latestVersion.isEmpty() || info.latestVersion == notifiedVersion)
        return false;
    notifiedVersion = info.latestVersion;
    return true;
}

void UpdaterCore::openReleasePage() const {
    auto i = getInfo();
    juce::URL(i.pageUrl.isNotEmpty() ? i.pageUrl : juce::String(kReleasesPage)).launchInDefaultBrowser();
}

void UpdaterCore::run() {
    if (job == Job::Download) doDownload();
    else doCheck(job == Job::CheckForced);
    job = Job::None;
}

static juce::String platformAssetSuffix() {
#if defined(CELLAL_UPDATE_ASSET_SUFFIX) // test builds only
    return CELLAL_UPDATE_ASSET_SUFFIX;
#elif JUCE_WINDOWS
    return "-Windows-Setup.exe";
#elif JUCE_MAC
    return "-macOS.pkg";
#else
    return {};
#endif
}

void UpdaterCore::doCheck(bool force) {
    auto settings = openSettings();
    const juce::int64 now = juce::Time::currentTimeMillis();
    juce::String json;

    if (!force && now - settings->getValue("lastCheckMs", "0").getLargeIntValue() < kCacheMs)
        json = settings->getValue("lastReleaseJson");

    if (json.isEmpty()) {
        int status = 0;
        auto opts = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                        .withExtraHeaders("User-Agent: CELLAL-Updater/" CELLAL_VERSION "\r\nAccept: application/vnd.github+json")
                        .withConnectionTimeoutMs(8000)
                        .withStatusCode(&status)
                        .withNumRedirectsToFollow(5);
        std::unique_ptr<juce::InputStream> in(juce::URL(kApiUrl).createInputStream(opts));
        if (in != nullptr) json = in->readEntireStreamAsString();
        if (threadShouldExit()) return;
        if (in == nullptr || status != 200 || json.isEmpty()) {
            const juce::ScopedLock sl(lock);
            info.state = State::Failed;
            info.error = in == nullptr ? juce::String::fromUTF8("Pas de connexion Internet")
                                       : "GitHub: HTTP " + juce::String(status);
            return;
        }
        settings->setValue("lastCheckMs", juce::String(now));
        settings->setValue("lastReleaseJson", json);
        settings->saveIfNeeded();
    }

    auto v = juce::JSON::parse(json);
    juce::String tag = v.getProperty("tag_name", "").toString();
    juce::String version = tag.trimCharactersAtStart("vV");
    juce::String notes = v.getProperty("body", "").toString();
    juce::String page = v.getProperty("html_url", kReleasesPage).toString();
    juce::String assetUrl, assetName, assetSha;
    const juce::String suffix = platformAssetSuffix();
    if (auto* assets = v.getProperty("assets", juce::var()).getArray())
        for (auto& a : *assets) {
            juce::String name = a.getProperty("name", "").toString();
            if (suffix.isNotEmpty() && name.endsWith(suffix)) {
                assetName = name;
                assetUrl = a.getProperty("browser_download_url", "").toString();
                juce::String digest = a.getProperty("digest", "").toString(); // "sha256:<hex>"
                assetSha = digest.startsWithIgnoreCase("sha256:") ? digest.substring(7).trim().toLowerCase() : juce::String();
            }
        }

    // show only what is new: drop the generic install instructions that follow
    const int installSection = notes.indexOf("## Installation");
    if (installSection > 0) notes = notes.substring(0, installSection);
    // light markdown clean-up for display
    notes = notes.replace("\r", "").replace("**", "").replace("## ", "").replace("### ", "").replace("`", "");

    const juce::ScopedLock sl(lock);
    info.latestVersion = version;
    info.notes = notes.trim();
    info.pageUrl = page;
    info.assetUrl = assetUrl;
    info.assetName = assetName;
    info.assetSha256 = assetSha;
    info.error.clear();
    info.state = (version.isNotEmpty() && isNewer(version, currentVersion())) ? State::Available : State::UpToDate;
}

void UpdaterCore::doDownload() {
    Info i = getInfo();
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CELLAL-update");
    dir.createDirectory();
    auto target = dir.getChildFile(i.assetName.isNotEmpty() ? i.assetName : "CELLAL-update.bin");
    auto partial = target.withFileExtension(target.getFileExtension() + ".part");
    partial.deleteFile();

    int status = 0;
    juce::StringPairArray headers;
    auto opts = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                    .withExtraHeaders("User-Agent: CELLAL-Updater/" CELLAL_VERSION)
                    .withConnectionTimeoutMs(15000)
                    .withStatusCode(&status)
                    .withResponseHeaders(&headers)
                    .withNumRedirectsToFollow(8);
    std::unique_ptr<juce::InputStream> in(juce::URL(i.assetUrl).createInputStream(opts));
    auto fail = [this](const juce::String& msg) {
        const juce::ScopedLock sl(lock);
        info.state = State::Failed;
        info.error = msg;
    };
    if (in == nullptr || (status != 0 && status >= 400)) { fail(juce::String::fromUTF8("Téléchargement impossible")); return; }

    juce::int64 total = in->getTotalLength();
    {
        juce::FileOutputStream out(partial);
        if (!out.openedOk()) { fail(juce::String::fromUTF8("Impossible d'écrire le fichier")); return; }
        juce::HeapBlock<char> buf(65536);
        juce::int64 done = 0;
        while (!in->isExhausted()) {
            if (threadShouldExit()) { out.flush(); partial.deleteFile(); return; }
            int n = in->read(buf.getData(), 65536);
            if (n <= 0) break;
            out.write(buf.getData(), (size_t) n);
            done += n;
            if (total > 0) {
                const juce::ScopedLock sl(lock);
                info.progress = (float) ((double) done / (double) total);
            }
        }
        out.flush();
        if (done < 100000 || (total > 0 && done != total)) { fail(juce::String::fromUTF8("Téléchargement incomplet")); partial.deleteFile(); return; }
    }
    // integrity check against the SHA-256 GitHub publishes for the asset
    if (i.assetSha256.isNotEmpty() && juce::SHA256(partial).toHexString().toLowerCase() != i.assetSha256) {
        partial.deleteFile();
        fail(juce::String::fromUTF8("Fichier téléchargé corrompu (somme de contrôle invalide)"));
        return;
    }
    target.deleteFile();
    if (!partial.moveFileTo(target)) { fail(juce::String::fromUTF8("Impossible d'écrire le fichier")); return; }

    {
        const juce::ScopedLock sl(lock);
        info.state = State::Downloaded;
        info.progress = 1.0f;
        info.downloadedFile = target;
    }
    // Launch the installer from the message thread. Only a copy of the file is captured, so
    // this is safe even if every plugin instance has been closed in the meantime.
#if ! defined(CELLAL_UPDATE_NO_LAUNCH)
    juce::MessageManager::callAsync([target] { target.startAsProcess(); });
#endif
}
