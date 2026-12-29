#pragma once

#include <juce_events/juce_events.h>

#include <functional>

namespace toys
{

/** Sends bug and crash reports to the TOYS report relay (TOYS_REPORT_SERVER + "/v1/report").
    Message thread API; the Post callback executes on a single background worker thread. */
class ReportSender final : public juce::ChangeBroadcaster
{
public:
    /** Sends JSON and returns HTTP status code (0 if unreachable). */
    using Post = std::function<int(const juce::String& json)>;

    /** Default transport using juce::WebInputStream with an 8 s timeout. */
    static Post system();

    /** Configured report relay base URL (TOYS_REPORT_SERVER). */
    static juce::String server();

    explicit ReportSender(Post = system());
    ~ReportSender() override;

    /** Serializes report as JSON and posts it. Ignored if a send is already in flight. */
    void send(const juce::var& report, std::function<void(int)> onFinished = {});

    /** Posts pre-serialized JSON directly. Ignored if a send is already in flight. */
    void sendRawJson(const juce::String& json, std::function<void(int)> onFinished = {});

    /** Resets state to "idle" and clears message when no send is active. */
    void reset();

    juce::String state() const;
    juce::String message() const;
    bool isSending() const noexcept;

    /** Friendly user-facing message for an HTTP status from the report relay. */
    static juce::String messageFor(int httpStatus);

private:
    static void cancelSystemSends();

    void finish(int httpStatus, std::function<void(int)> onFinished);

    Post post_;
    juce::String state_ { "idle" };
    juce::String message_;
    juce::ThreadPool network_ { juce::ThreadPoolOptions().withThreadName("TOYS reports").withNumberOfThreads(1) };

    JUCE_DECLARE_WEAK_REFERENCEABLE(ReportSender)
    JUCE_DECLARE_NON_COPYABLE(ReportSender)
};

using ToysReportSender = ReportSender;

namespace plugin
{
    using ToysReportSender = ::toys::ReportSender;
}

} // namespace toys
