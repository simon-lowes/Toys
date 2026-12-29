#include "ToysReportSender.h"
#include "ToysBuildInfo.h"

#include <atomic>
#include <mutex>

namespace toys
{

namespace
{
    std::mutex activeLock;
    juce::WebInputStream* activeStream = nullptr;
    bool closing = false;
    std::atomic<int> liveInstances { 0 };
}

juce::String ReportSender::server()
{
    return buildInfo::reportServer();
}

ReportSender::Post ReportSender::system()
{
    return [](const juce::String& json) -> int
    {
        auto base = server();
        while (base.endsWithChar('/'))
            base = base.dropLastCharacters(1);

        if (base.isEmpty())
            return 0;

        juce::WebInputStream stream(juce::URL(base + "/v1/report").withPOSTData(json), true);
        stream.withExtraHeaders("Content-Type: application/json").withConnectionTimeout(8000);

        {
            const std::lock_guard lock(activeLock);
            if (closing)
                return 0;
            activeStream = &stream;
        }

        const int status = stream.connect(nullptr) ? stream.getStatusCode() : 0;

        const std::lock_guard lock(activeLock);
        if (activeStream == &stream)
            activeStream = nullptr;
        return status;
    };
}

void ReportSender::cancelSystemSends()
{
    const std::lock_guard lock(activeLock);
    closing = true;
    if (activeStream != nullptr)
        activeStream->cancel();
}

ReportSender::ReportSender(Post p)
    : post_(std::move(p))
{
    if (liveInstances.fetch_add(1, std::memory_order_relaxed) == 0)
    {
        const std::lock_guard lock(activeLock);
        closing = false;
    }
}

ReportSender::~ReportSender()
{
    const bool isLast = liveInstances.fetch_sub(1, std::memory_order_acq_rel) == 1;
    if (isLast)
        cancelSystemSends();

    network_.removeAllJobs(true, 10000);

    if (isLast)
    {
        const std::lock_guard lock(activeLock);
        closing = false;
    }
}

juce::String ReportSender::messageFor(int httpStatus)
{
    if (httpStatus == 200)
        return "Sent. Thank you: it helps a lot.";

    if (httpStatus == 0)
        return "Couldn't reach the report server. Check your internet connection and try again, "
               "or use Copy Diagnostics instead.";

    if (httpStatus == 429)
        return "Too many reports from this computer right now. Wait ten minutes and try again, "
               "or use Copy Diagnostics instead.";

    if (httpStatus == 400 || httpStatus == 413)
        return "The report server didn't accept this report. Use Copy Diagnostics instead.";

    return "The report server couldn't send this right now. Try again later, "
           "or use Copy Diagnostics instead.";
}

void ReportSender::send(const juce::var& report, std::function<void(int)> onFinished)
{
    sendRawJson(juce::JSON::toString(report, true), std::move(onFinished));
}

void ReportSender::sendRawJson(const juce::String& json, std::function<void(int)> onFinished)
{
    if (isSending())
        return;

    state_ = "sending";
    message_ = juce::String(juce::CharPointer_UTF8("Sending\xe2\x80\xa6"));
    sendChangeMessage();

    network_.addJob([weak = juce::WeakReference<ReportSender>(this),
                     post = post_,
                     json,
                     onFinished = std::move(onFinished)]() mutable
    {
        const int status = post ? post(json) : 0;

        juce::MessageManager::callAsync([weak, status, onFinished = std::move(onFinished)]() mutable
        {
            if (auto* self = weak.get())
                self->finish(status, std::move(onFinished));
        });
    });
}

void ReportSender::finish(int httpStatus, std::function<void(int)> onFinished)
{
    state_ = (httpStatus == 200) ? "sent" : "failed";
    message_ = messageFor(httpStatus);
    sendChangeMessage();

    if (onFinished)
        onFinished(httpStatus);
}

void ReportSender::reset()
{
    if (isSending())
        return;

    state_ = "idle";
    message_ = {};
    sendChangeMessage();
}

juce::String ReportSender::state() const
{
    return state_;
}

juce::String ReportSender::message() const
{
    return message_;
}

bool ReportSender::isSending() const noexcept
{
    return state_ == "sending";
}

} // namespace toys
