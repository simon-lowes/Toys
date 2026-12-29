#include "ToysBuildInfo.h"
#include "ToysCrashReports.h"
#include "ToysPluginProcessor.h"
#include "ToysReportSender.h"

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace
{

int g_failures = 0;

void check(bool condition, const char* expr, int line)
{
    if (! condition)
    {
        std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
        ++g_failures;
    }
}

void checkEquals(const juce::String& actual, const juce::String& expected, const char* expr, int line)
{
    if (actual != expected)
    {
        std::fprintf(stderr, "[FAIL] line %d: %s\n  actual:   \"%s\"\n  expected: \"%s\"\n",
                     line, expr, actual.toRawUTF8(), expected.toRawUTF8());
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)
#define CHECK_EQ(actual, expected) checkEquals((actual), (expected), #actual " == " #expected, __LINE__)

struct WatchdogTimer final : public juce::Timer
{
    std::function<void()> onTimeout;
    explicit WatchdogTimer(std::function<void()> cb, int timeoutMs)
        : onTimeout(std::move(cb))
    {
        startTimer(timeoutMs);
    }
    void timerCallback() override
    {
        stopTimer();
        if (onTimeout)
            onTimeout();
    }
};

void testBuildInfo()
{
    const auto ver = toys::buildInfo::version();
    const auto bn = toys::buildInfo::buildNumber();
    const auto hash = toys::buildInfo::gitHash();
    const auto line = toys::buildInfo::buildLine();
    const auto header = toys::buildInfo::diagnosticHeader();

    CHECK(ver.isNotEmpty());
    CHECK(bn.isNotEmpty());
    CHECK(hash.isNotEmpty());

    if (bn == "local")
        CHECK_EQ(line, "v" + ver + "  local (" + hash + ")");
    else
        CHECK_EQ(line, "v" + ver + "  build " + bn + " (" + hash + ")");

    CHECK(header.startsWith("TOYS "));
    CHECK_EQ(header, "TOYS " + line);
    CHECK_EQ(toys::ReportSender::server(), toys::buildInfo::reportServer());
}

void testScrubHomePath()
{
    using toys::crashReports::scrubHomePath;

    CHECK_EQ(scrubHomePath("/Users/alice/Music/Project.als"), "~/Music/Project.als");
    CHECK_EQ(scrubHomePath("/home/bob/proj"), "~/proj");
    CHECK_EQ(scrubHomePath("C:\\Users\\eve\\song.rpp"), "~/song.rpp");
    CHECK_EQ(scrubHomePath("c:/users/eve/Desktop/session.cpr"), "~/Desktop/session.cpr");
    CHECK_EQ(scrubHomePath("/home/bob"), "~");
    CHECK_EQ(scrubHomePath("/Users/alice/"), "~/");
    CHECK_EQ(scrubHomePath("C:\\Users\\eve\\"), "~/");

    // Multi-line mixed diagnostic block
    CHECK_EQ(scrubHomePath("Host: /Users/alice/Applications/Live.app\nProject=/home/bob/Set.als\nBackup: C:\\Users\\eve\\bak.wav"),
             "Host: ~/Applications/Live.app\nProject=~/Set.als\nBackup: ~/bak.wav");

    // Current user home directory scrubbing
    auto currentHome = juce::File::getSpecialLocation(juce::File::userHomeDirectory).getFullPathName();
    while (currentHome.length() > 1 && (currentHome.endsWithChar('/') || currentHome.endsWithChar('\\')))
        currentHome = currentHome.dropLastCharacters(1);
    if (currentHome.length() >= 3)
    {
        CHECK_EQ(scrubHomePath(currentHome + "/Documents/Toys/preset.toyspreset"),
                 "~/Documents/Toys/preset.toyspreset");
        // Generic /home/<name>, /Users/<name>, and <drive>:\Users\<name> are all scrubbed for privacy.
        const auto sibling = currentHome + "2/project.als";
        const bool isWinUsers = sibling.length() >= 10
            && juce::CharacterFunctions::isLetter(sibling[0])
            && sibling[1] == ':'
            && (sibling.substring(2, 9).equalsIgnoreCase("\\Users\\")
                || sibling.substring(2, 9).equalsIgnoreCase("/Users/"));
        if (sibling.startsWith("/home/") || sibling.startsWith("/Users/") || isWinUsers)
            CHECK_EQ(scrubHomePath(sibling), "~/project.als");
        else
            CHECK_EQ(scrubHomePath(sibling), sibling);
    }

    // Non-home paths remain untouched
    CHECK_EQ(scrubHomePath("/usr/lib/libfoo.so"), "/usr/lib/libfoo.so");
    CHECK_EQ(scrubHomePath("https://toys.simonlowes.cloud/Users/alice/test"),
             "https://toys.simonlowes.cloud/Users/alice/test");
    CHECK_EQ(scrubHomePath(""), "");
}

void testAtomicClaimAndComplete()
{
    using toys::crashReports::claimPending;
    using toys::crashReports::completeClaim;

    const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getChildFile("toys_telemetry_claim_test_" + juce::String(juce::Time::currentTimeMillis())
                      + "_" + juce::String(juce::Random::getSystemRandom().nextInt(100000)));
    CHECK(tempDir.createDirectory());

    const auto jsonFile = tempDir.getChildFile("crash-100.json");
    const auto txtFile = tempDir.getChildFile("crash-100.txt");
    const auto sendingFile = tempDir.getChildFile("crash-100.sending");

    CHECK(jsonFile.replaceWithText("{\"kind\":\"crash\",\"source\":\"native\",\"details\":\"TOYS test\",\"crash\":\"boom\"}"));
    CHECK(txtFile.replaceWithText("TOYS crashed: SIGSEGV"));

    // First claim renames .json -> .sending atomically
    auto claim1 = claimPending(tempDir);
    CHECK(claim1.has_value());
    if (claim1.has_value())
    {
        CHECK(! jsonFile.existsAsFile());
        CHECK(sendingFile.existsAsFile());
        CHECK(claim1->sendingFile == sendingFile);
        CHECK(claim1->txtFile == txtFile);
        CHECK(claim1->jsonText.contains("\"boom\""));
    }

    // Second immediate claim sees nothing (prevents double-send across instances)
    auto claim2 = claimPending(tempDir);
    CHECK(! claim2.has_value());

    // Delivery failure restores .sending -> .json while preserving .txt
    if (claim1.has_value())
    {
        completeClaim(*claim1, false);
        CHECK(jsonFile.existsAsFile());
        CHECK(! sendingFile.existsAsFile());
        CHECK(txtFile.existsAsFile());
    }

    // Re-claim succeeds and delivery success deletes both .sending and .txt
    auto claim3 = claimPending(tempDir);
    CHECK(claim3.has_value());
    if (claim3.has_value())
    {
        CHECK(sendingFile.existsAsFile());
        completeClaim(*claim3, true);
        CHECK(! sendingFile.existsAsFile());
        CHECK(! jsonFile.existsAsFile());
        CHECK(! txtFile.existsAsFile());
    }

    tempDir.deleteRecursively();
}

void testFormatCrashJson()
{
    using toys::crashReports::formatCrashJson;

    // Include quotes, backslashes, CR, LF, TAB, and control bytes 0x01..0x1f
    std::string ctrl;
    for (int c = 1; c < 0x20; ++c)
        ctrl.push_back(static_cast<char>(c));

    const std::string details = "TOYS v1.0.0  local (dev)\r\nHost: \"Live\" \\ C:\\Users\\eve\t" + ctrl;
    const std::string steps = "step1 \"quoted\"\nstep2 \\ path\r\n\t" + ctrl;
    const std::string crashText = "TOYS crashed: SIGSEGV\r\n\"bad\" \\ frame\t" + ctrl;

    char buf[65536] {};
    const size_t written = formatCrashJson(buf, sizeof(buf), details.c_str(), steps.c_str(), crashText.c_str());

    CHECK(written > 0);
    CHECK(written < sizeof(buf));
    CHECK(buf[written] == '\0');
    CHECK(std::strlen(buf) == written);

    juce::var parsed;
    const auto err = juce::JSON::parse(juce::String::fromUTF8(buf, static_cast<int>(written)), parsed);
    CHECK(err.wasOk());
    CHECK(parsed.isObject());

    if (parsed.isObject())
    {
        CHECK_EQ(parsed.getProperty("kind", "").toString(), "crash");
        CHECK_EQ(parsed.getProperty("source", "").toString(), "native");
        CHECK(parsed.getProperty("details", "").toString().startsWith("TOYS "));
        CHECK_EQ(parsed.getProperty("details", "").toString(), juce::String::fromUTF8(details.data(), static_cast<int>(details.size())));
        CHECK_EQ(parsed.getProperty("steps", "").toString(), juce::String::fromUTF8(steps.data(), static_cast<int>(steps.size())));
        CHECK_EQ(parsed.getProperty("crash", "").toString(), juce::String::fromUTF8(crashText.data(), static_cast<int>(crashText.size())));
    }

    // Small buffer / null-input safety (no crash, valid NUL termination)
    char tiny[2] {};
    CHECK(formatCrashJson(tiny, 1, "TOYS", "s", "c") == 0);
    CHECK(tiny[0] == '\0');
    CHECK(formatCrashJson(nullptr, 10, "TOYS", "s", "c") == 0);

    // Null strings treated as empty
    char nullFields[256] {};
    const size_t n = formatCrashJson(nullFields, sizeof(nullFields), nullptr, nullptr, nullptr);
    CHECK(n > 0);
    juce::var parsedNull;
    CHECK(juce::JSON::parse(juce::String::fromUTF8(nullFields, static_cast<int>(n)), parsedNull).wasOk());
    CHECK_EQ(parsedNull.getProperty("kind", "").toString(), "crash");
    CHECK_EQ(parsedNull.getProperty("source", "").toString(), "native");
}

void testStepsAndSnapshot()
{
    for (int i = 0; i < 20; ++i)
        toys::crashReports::step("event-" + juce::String(i));

    const auto recent = toys::crashReports::recentSteps();
    // Ring buffer holds 16 entries: events 0..3 evicted, 4..19 retained
    CHECK(! recent.contains("event-0\n"));
    CHECK(! recent.contains("event-3\n"));
    CHECK(recent.contains("event-4"));
    CHECK(recent.contains("event-19"));

    toys::crashReports::updateStateSnapshot("TOYS v1.0.0  local (dev)\nSnapshot ok");
    CHECK(toys::crashReports::recentSteps().isNotEmpty());
}

void testReportSenderStateTransitions()
{
    struct ChangeLog final : public juce::ChangeListener
    {
        toys::ReportSender& sender;
        std::vector<juce::String> states;

        explicit ChangeLog(toys::ReportSender& s) : sender(s)
        {
            sender.addChangeListener(this);
        }
        ~ChangeLog() override
        {
            sender.removeChangeListener(this);
        }
        void changeListenerCallback(juce::ChangeBroadcaster*) override
        {
            states.push_back(sender.state());
        }
    };

    std::atomic<int> doneCount { 0 };
    std::atomic<bool> timedOut { false };
    auto maybeStop = [&] {
       #if ! JUCE_MAC
        if (doneCount.load() == 3)
            juce::MessageManager::getInstance()->stopDispatchLoop();
       #endif
    };

    // Case 1: 200 OK -> idle -> sending -> sent
    toys::ReportSender sender200([](const juce::String& json) -> int {
        CHECK(json.contains("\"TOYS test\""));
        return 200;
    });
    ChangeLog log200(sender200);
    CHECK_EQ(sender200.state(), "idle");
    CHECK(! sender200.isSending());

    int status200 = -1;
    bool finished200 = false;
    auto* report1 = new juce::DynamicObject();
    report1->setProperty("kind", "bug");
    report1->setProperty("details", "TOYS test");

    sender200.send(juce::var(report1), [&](int status) {
        status200 = status;
        finished200 = true;
        CHECK(status == 200);
        CHECK_EQ(sender200.state(), "sent");
        CHECK(! sender200.isSending());
        CHECK(sender200.message().containsIgnoreCase("Sent"));
        sender200.reset();
        CHECK_EQ(sender200.state(), "idle");
        CHECK(sender200.message().isEmpty());
        doneCount.fetch_add(1);
        maybeStop();
    });
    CHECK_EQ(sender200.state(), "sending");
    CHECK(sender200.isSending());

    // Case 2: 503 -> idle -> sending -> failed
    toys::ReportSender sender503([](const juce::String&) -> int { return 503; });
    int status503 = -1;
    bool finished503 = false;
    auto* report2 = new juce::DynamicObject();
    report2->setProperty("kind", "bug");
    report2->setProperty("details", "TOYS test");

    sender503.send(juce::var(report2), [&](int status) {
        status503 = status;
        finished503 = true;
        CHECK(status == 503);
        CHECK_EQ(sender503.state(), "failed");
        CHECK_EQ(sender503.message(), toys::ReportSender::messageFor(503));
        CHECK(sender503.message().containsIgnoreCase("Copy Diagnostics"));
        doneCount.fetch_add(1);
        maybeStop();
    });
    CHECK_EQ(sender503.state(), "sending");

    // Case 3: 0 (unreachable) -> idle -> sending -> failed
    toys::ToysReportSender sender0([](const juce::String&) -> int { return 0; });
    int status0 = -1;
    bool finished0 = false;

    sender0.sendRawJson("{\"kind\":\"crash\",\"details\":\"TOYS test\",\"crash\":\"x\"}", [&](int status) {
        status0 = status;
        finished0 = true;
        CHECK(status == 0);
        CHECK_EQ(sender0.state(), "failed");
        CHECK_EQ(sender0.message(), toys::ReportSender::messageFor(0));
        CHECK(sender0.message().containsIgnoreCase("Copy Diagnostics"));
        doneCount.fetch_add(1);
        maybeStop();
    });
    CHECK_EQ(sender0.state(), "sending");

   #if JUCE_MAC
    const auto deadline = juce::Time::currentTimeMillis() + 5000;
    while (doneCount.load() < 3)
    {
        if (juce::Time::currentTimeMillis() >= deadline)
        {
            timedOut.store(true);
            break;
        }
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.02, true);
    }
   #else
    WatchdogTimer watchdog([&] {
        timedOut.store(true);
        juce::MessageManager::getInstance()->stopDispatchLoop();
    }, 5000);

    juce::MessageManager::getInstance()->runDispatchLoop();
    watchdog.stopTimer();
   #endif

    CHECK(! timedOut.load());
    CHECK(finished200 && status200 == 200);
    CHECK(finished503 && status503 == 503);
    CHECK(finished0 && status0 == 0);
    CHECK(! log200.states.empty());

    // Verify plugin namespace alias compiles identically
    toys::plugin::ToysReportSender* aliasPtr = nullptr;
    (void) aliasPtr;

    CHECK(toys::ReportSender::messageFor(429).containsIgnoreCase("ten minutes"));
    CHECK(toys::ReportSender::messageFor(400).containsIgnoreCase("Copy Diagnostics"));
    CHECK(toys::ReportSender::messageFor(413).containsIgnoreCase("Copy Diagnostics"));
}

void testDiagnosticDetails()
{
    // Single-effect plugin processor
    {
        toys::plugin::ToysPluginProcessor proc(toys::ToyId::Guillotine);
        proc.prepareToPlay(48000.0, 256);
        const auto details = proc.buildDiagnosticDetails();

        CHECK(details.startsWith("TOYS "));
        CHECK(details.contains("Guillotine"));
        CHECK(details.contains("TyGu"));
        CHECK(details.contains("Sample rate:"));
        CHECK(details.contains("Block size:"));
        CHECK(details.contains("Preset:"));
        CHECK(! details.contains("/home/"));
        CHECK(! details.contains("/Users/"));
    }

    // Multi-effect ToyBoxRack processor
    {
        toys::plugin::ToysPluginProcessor rack(toys::ToyId::ToyBoxRack);
        rack.prepareToPlay(44100.0, 512);
        const auto details = rack.buildDiagnosticDetails();

        CHECK(details.startsWith("TOYS "));
        CHECK(details.contains("ToyBox Rack"));
        CHECK(details.contains("TyRk"));
        CHECK(details.contains("Sample rate:"));
        CHECK(details.contains("Block size:"));
        CHECK(! details.contains("/home/"));
        CHECK(! details.contains("/Users/"));
    }
}

} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    testBuildInfo();
    testScrubHomePath();
    testAtomicClaimAndComplete();
    testFormatCrashJson();
    testStepsAndSnapshot();
    testReportSenderStateTransitions();
    testDiagnosticDetails();

    if (g_failures > 0)
    {
        std::fprintf(stderr, "toys_test_telemetry FAILED with %d failure(s).\n", g_failures);
        return 1;
    }

    std::printf("toys_test_telemetry PASSED (all checks OK).\n");
    return 0;
}
