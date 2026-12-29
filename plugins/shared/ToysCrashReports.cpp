#include "ToysCrashReports.h"
#include "ToysBuildInfo.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iterator>
#include <mutex>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <dlfcn.h>
 #include <execinfo.h>
 #include <fcntl.h>
 #include <sys/wait.h>
 #include <unistd.h>
 #if defined(__APPLE__)
  #include <mach-o/dyld.h>
  #include <mach-o/loader.h>
  #include <mach/vm_prot.h>
 #elif defined(__linux__)
  #include <link.h>
 #endif
#endif

namespace toys::crashReports
{

namespace
{
    //==========================================================================
    // Pre-allocated state read by the crash handler (zero heap allocations, no locks).

    constexpr int stepCount = 16;
    constexpr size_t stepLength = 160;
    constexpr size_t pathLength = 2048;
    constexpr size_t aboutLength = 2048;
    constexpr size_t snapshotLength = 12288;   // 12 KiB per double-buffer slot
    constexpr size_t crashTextLength = 16384;
    constexpr size_t stepsTextLength = 4096;
    constexpr size_t crashJsonLength = 65536;  // 64 KiB static JSON buffer
    constexpr size_t reportUrlLength = 1024;

    struct Step
    {
        std::atomic<std::int64_t> when { 0 }; // ms since 1970, 0: empty
        std::array<char, stepLength> text {};
    };

    std::array<Step, stepCount> steps;
    std::atomic<std::uint32_t> nextStep { 0 };
    std::mutex stepsLock; // serializes step()/recentSteps(); crash handler reads lock-free

    std::array<std::array<char, snapshotLength>, 2> snapshotSlots {};
    std::atomic<int> activeSnapshotSlot { 0 };
    std::mutex snapshotWriteLock; // serializes updateStateSnapshot() writers; crash handler reads lock-free

    std::array<char, pathLength> folderPath {};      // ends with platform separator
    std::array<char, aboutLength> aboutText {};
    std::array<char, reportUrlLength> reportUrl {};  // "<server>/v1/report", empty when disabled
    std::atomic<bool> installed { false };
    std::atomic<bool> writing { false };             // one crash report per process

    char crashTextBuf[crashTextLength] {};
    char stepsTextBuf[stepsTextLength] {};
    char crashJsonBuf[crashJsonLength] {};
    char txtPathBuf[pathLength + 48] {};
    char jsonPathBuf[pathLength + 48] {};
    std::uint64_t processId = 0;

   #if JUCE_WINDOWS
    std::uintptr_t moduleStart = 0, moduleEnd = 0;

    bool isOurs(std::uintptr_t address) noexcept
    {
        return address >= moduleStart && address < moduleEnd;
    }
   #else
    struct AddressRange
    {
        std::uintptr_t start = 0;
        std::uintptr_t end = 0;
    };

    // Captured once in installHandlers() so onSignal() never calls dladdr()
    // (which takes the dynamic linker lock and is not async-signal-safe).
    std::uintptr_t moduleBase = 0;
    std::array<AddressRange, 8> moduleRanges {};
    size_t moduleRangeCount = 0;

    bool isOurs(std::uintptr_t address) noexcept
    {
        for (size_t i = 0; i < moduleRangeCount; ++i)
            if (address >= moduleRanges[i].start && address < moduleRanges[i].end)
                return true;

        return false;
    }
   #endif

    void copyText(char* destination, size_t size, const char* source) noexcept
    {
        if (destination == nullptr || size == 0)
            return;

        size_t i = 0;
        if (source != nullptr)
        {
            for (; i + 1 < size && source[i] != '\0'; ++i)
                destination[i] = source[i];
        }
        destination[i] = '\0';
    }

    //==========================================================================
    // Zero-allocation buffer writer (used for crash .txt and steps snapshots).

    struct BufferWriter
    {
        char* buffer = nullptr;
        size_t cap = 0;
        size_t used = 0;

        void reset(char* dst, size_t capacity) noexcept
        {
            buffer = dst;
            cap = capacity;
            used = 0;
            if (buffer != nullptr && cap > 0)
                buffer[0] = '\0';
        }

        BufferWriter& appendChar(char ch) noexcept
        {
            if (buffer != nullptr && used + 1 < cap)
            {
                buffer[used++] = ch;
                buffer[used] = '\0';
            }
            return *this;
        }

        BufferWriter& operator<<(const char* text) noexcept
        {
            for (; text != nullptr && *text != '\0'; ++text)
                appendChar(*text);
            return *this;
        }

        BufferWriter& number(std::uint64_t value, unsigned base = 10) noexcept
        {
            char digits[24];
            int n = 0;
            do
            {
                const auto d = static_cast<unsigned>(value % base);
                digits[n++] = static_cast<char>(d < 10 ? '0' + d : 'a' + d - 10);
                value /= base;
            } while (value != 0 && n < 24);

            if (base == 16)
            {
                appendChar('0');
                appendChar('x');
            }
            while (n > 0)
                appendChar(digits[--n]);
            return *this;
        }

        BufferWriter& hex(std::uintptr_t value) noexcept
        {
            return number(value, 16);
        }
    };

    BufferWriter crashTextWriter;
    BufferWriter stepsTextWriter;

    void writeStepsLockFree(BufferWriter& out) noexcept
    {
        const auto end = nextStep.load(std::memory_order_acquire);

        for (std::uint32_t i = end > stepCount ? end - stepCount : 0; i < end; ++i)
        {
            const auto& s = steps[i % stepCount];
            const auto when = s.when.load(std::memory_order_acquire);
            if (when == 0)
                continue;

            char text[stepLength];
            std::memcpy(text, s.text.data(), stepLength);
            text[stepLength - 1] = '\0';
            out.number(static_cast<std::uint64_t>(when)) << " " << text << "\n";
        }
    }

    const char* currentDetailsSnapshot() noexcept
    {
        const int slot = activeSnapshotSlot.load(std::memory_order_acquire);
        const char* snap = snapshotSlots[static_cast<size_t>(slot & 1)].data();
        if (snap[0] != '\0')
            return snap;
        return aboutText.data();
    }

    void appendNumber(char* path, size_t& length, size_t size, std::uint64_t value) noexcept
    {
        char digits[24];
        int n = 0;
        do
        {
            digits[n++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0 && n < 24);

        while (n > 0 && length + 1 < size)
            path[length++] = digits[--n];
    }

    void buildReportPath(char* path, size_t size, std::uint64_t epochSec, const char* ext) noexcept
    {
        copyText(path, size, folderPath.data());
        auto length = std::strlen(path);

        const char* prefix = "crash-";
        for (; *prefix != '\0' && length + 1 < size; ++prefix)
            path[length++] = *prefix;

        appendNumber(path, length, size, epochSec);
        if (length + 1 < size)
            path[length++] = '-';
        appendNumber(path, length, size, processId);

        for (; ext != nullptr && *ext != '\0' && length + 1 < size; ++ext)
            path[length++] = *ext;

        if (size > 0)
            path[std::min(length, size - 1)] = '\0';
    }

    //==========================================================================
    // Zero-allocation RFC 8259 JSON string escaping helpers.

    struct JsonWriter
    {
        char* out = nullptr;
        size_t cap = 0;
        size_t used = 0;

        bool canFit(size_t extra, size_t reserve) const noexcept
        {
            return out != nullptr && used + extra + reserve < cap;
        }

        void putRaw(char ch) noexcept
        {
            if (out != nullptr && used + 1 < cap)
                out[used++] = ch;
        }

        void putLiteral(const char* s, size_t reserve = 0) noexcept
        {
            if (s == nullptr)
                return;
            for (; *s != '\0' && canFit(1, reserve); ++s)
                out[used++] = *s;
        }

        void putEscapedContent(const char* s, size_t reserve) noexcept
        {
            if (s == nullptr)
                return;

            static constexpr char hexDigits[] = "0123456789abcdef";

            for (const auto* p = reinterpret_cast<const unsigned char*>(s); *p != 0; ++p)
            {
                const unsigned char c = *p;
                switch (c)
                {
                    case '"':
                        if (! canFit(2, reserve)) return;
                        out[used++] = '\\'; out[used++] = '"';
                        break;
                    case '\\':
                        if (! canFit(2, reserve)) return;
                        out[used++] = '\\'; out[used++] = '\\';
                        break;
                    case '\b':
                        if (! canFit(2, reserve)) return;
                        out[used++] = '\\'; out[used++] = 'b';
                        break;
                    case '\f':
                        if (! canFit(2, reserve)) return;
                        out[used++] = '\\'; out[used++] = 'f';
                        break;
                    case '\n':
                        if (! canFit(2, reserve)) return;
                        out[used++] = '\\'; out[used++] = 'n';
                        break;
                    case '\r':
                        if (! canFit(2, reserve)) return;
                        out[used++] = '\\'; out[used++] = 'r';
                        break;
                    case '\t':
                        if (! canFit(2, reserve)) return;
                        out[used++] = '\\'; out[used++] = 't';
                        break;
                    default:
                        if (c < 0x20)
                        {
                            if (! canFit(6, reserve)) return;
                            out[used++] = '\\';
                            out[used++] = 'u';
                            out[used++] = '0';
                            out[used++] = '0';
                            out[used++] = hexDigits[(c >> 4) & 0x0f];
                            out[used++] = hexDigits[c & 0x0f];
                        }
                        else
                        {
                            if (! canFit(1, reserve)) return;
                            out[used++] = static_cast<char>(c);
                        }
                        break;
                }
            }
        }
    };

    //==========================================================================
    // Scrubbing helper predicates.

    bool isPrefixBoundary(juce::juce_wchar ch) noexcept
    {
        return ch == 0 || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'
            || ch == ':' || ch == '=' || ch == '"' || ch == '\''
            || ch == '(' || ch == '[' || ch == '{' || ch == ',' || ch == ';';
    }

    bool isUserEndDelimiter(juce::juce_wchar ch) noexcept
    {
        return ch == 0 || ch == '/' || ch == '\\' || ch == ' ' || ch == '\t'
            || ch == '\r' || ch == '\n' || ch == '"' || ch == '\''
            || ch == ')' || ch == ']' || ch == '}' || ch == ',' || ch == ';' || ch == ':';
    }

    bool isAsciiLetter(juce::juce_wchar ch) noexcept
    {
        return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
    }

    bool matchAsciiLiteral(const juce::String& text, int pos, const char* literal, bool caseInsensitive) noexcept
    {
        int i = 0;
        for (; literal[i] != '\0'; ++i)
        {
            if (pos + i >= text.length())
                return false;

            auto a = text[pos + i];
            auto b = static_cast<juce::juce_wchar>(static_cast<unsigned char>(literal[i]));
            if (caseInsensitive)
            {
                if (a >= 'A' && a <= 'Z') a += ('a' - 'A');
                if (b >= 'A' && b <= 'Z') b += ('a' - 'A');
            }
            if (a != b)
                return false;
        }
        return true;
    }

    bool matchHomeDir(const juce::String& text, int pos, const juce::String& home, bool caseInsensitive, int& matchLen) noexcept
    {
        const int len = home.length();
        if (len < 3 || pos + len > text.length())
            return false;

        for (int i = 0; i < len; ++i)
        {
            auto a = text[pos + i];
            auto b = home[i];
            if ((a == '/' || a == '\\') && (b == '/' || b == '\\'))
                continue;
            if (caseInsensitive)
            {
                if (a >= 'A' && a <= 'Z') a += ('a' - 'A');
                if (b >= 'A' && b <= 'Z') b += ('a' - 'A');
            }
            if (a != b)
                return false;
        }

        const int end = pos + len;
        if (end < text.length())
        {
            const auto next = text[end];
            if (! isUserEndDelimiter(next))
                return false;
        }

        matchLen = len;
        return true;
    }

    //==========================================================================
   #if JUCE_WINDOWS

    PVOID vectoredHandler = nullptr;
    void (__cdecl* previousAbort)(int) = nullptr;
    bool abortInstalled = false;

    const char* baseName(const char* path) noexcept
    {
        const char* name = path;
        for (const char* p = path; p != nullptr && *p != '\0'; ++p)
            if (*p == '/' || *p == '\\')
                name = p + 1;
        return name;
    }

    const char* exceptionName(DWORD code) noexcept
    {
        switch (code)
        {
            case EXCEPTION_ACCESS_VIOLATION:      return "access violation";
            case EXCEPTION_ILLEGAL_INSTRUCTION:   return "illegal instruction";
            case EXCEPTION_PRIV_INSTRUCTION:      return "privileged instruction";
            case EXCEPTION_INT_DIVIDE_BY_ZERO:    return "integer divide by zero";
            case EXCEPTION_STACK_OVERFLOW:        return "stack overflow";
            case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "array bounds exceeded";
            case EXCEPTION_IN_PAGE_ERROR:         return "in-page error";
            case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned data";
            default:                              return nullptr;
        }
    }

    void writeModuleAndOffset(BufferWriter& out, std::uintptr_t address) noexcept
    {
        HMODULE module = nullptr;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCSTR>(address), &module) && module != nullptr)
        {
            static char name[MAX_PATH];
            name[0] = '\0';
            GetModuleFileNameA(module, name, MAX_PATH);
            out << (isOurs(address) ? "TOYS" : baseName(name)) << "+";
            out.hex(address - reinterpret_cast<std::uintptr_t>(module));
        }
        else
        {
            out.hex(address);
        }
    }

    bool writeFileAllWin(const char* utf8Path, const char* data, size_t len) noexcept
    {
        static wchar_t widePath[pathLength + 48];
        if (MultiByteToWideChar(CP_UTF8, 0, utf8Path, -1, widePath, static_cast<int>(std::size(widePath))) == 0)
            return false;

        HANDLE h = CreateFileW(widePath, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;

        size_t done = 0;
        while (done < len)
        {
            DWORD written = 0;
            const auto chunk = static_cast<DWORD>(std::min<size_t>(len - done, 65536));
            if (! WriteFile(h, data + done, chunk, &written, nullptr) || written == 0)
                break;
            done += static_cast<size_t>(written);
        }
        CloseHandle(h);
        return done == len;
    }

    bool isSafeCmdArg(const char* s) noexcept
    {
        if (s == nullptr || s[0] == '\0')
            return false;

        for (; *s != '\0'; ++s)
        {
            const char c = *s;
            if (c == '"' || c == '&' || c == '|' || c == '<' || c == '>' || c == '^'
                || c == '%' || c == '\r' || c == '\n')
                return false;
        }
        return true;
    }

    void spawnAutoSenderWin(const char* jsonPath, const char* txtPath) noexcept
    {
       #if TOYS_AUTO_CRASH_REPORT
        if (reportUrl[0] == '\0')
            return;

        if (! isSafeCmdArg(jsonPath) || ! isSafeCmdArg(txtPath) || ! isSafeCmdArg(reportUrl.data()))
            return;

        static char cmdUtf8[pathLength * 2 + reportUrlLength + 256];
        static wchar_t cmdWide[pathLength * 2 + reportUrlLength + 256];
        BufferWriter cw;
        cw.reset(cmdUtf8, sizeof(cmdUtf8));
        cw << "C:\\Windows\\System32\\cmd.exe /c C:\\Windows\\System32\\curl.exe -fsS --max-time 8 -H \"Content-Type: application/json\" --data-binary \"@"
           << jsonPath << "\" \"" << reportUrl.data()
           << "\" && del /q \"" << jsonPath << "\" \"" << txtPath << "\"";

        if (MultiByteToWideChar(CP_UTF8, 0, cmdUtf8, -1, cmdWide, static_cast<int>(std::size(cmdWide))) == 0)
            return;

        STARTUPINFOW si {};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi {};
        if (CreateProcessW(L"C:\\Windows\\System32\\cmd.exe", cmdWide, nullptr, nullptr, FALSE,
                           CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, nullptr, &si, &pi))
        {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
       #else
        (void) jsonPath;
        (void) txtPath;
       #endif
    }

    void writeReport(const char* what, std::uintptr_t faultAddress, std::uintptr_t accessAddress) noexcept
    {
        if (writing.exchange(true))
            return;

        const auto epoch = static_cast<std::uint64_t>(std::time(nullptr));
        buildReportPath(txtPathBuf, sizeof(txtPathBuf), epoch, ".txt");
        buildReportPath(jsonPathBuf, sizeof(jsonPathBuf), epoch, ".json");

        crashTextWriter.reset(crashTextBuf, sizeof(crashTextBuf));
        crashTextWriter << "TOYS crashed: " << what;
        if (faultAddress != 0)
        {
            crashTextWriter << " at ";
            writeModuleAndOffset(crashTextWriter, faultAddress);
        }
        if (accessAddress != 0)
        {
            crashTextWriter << ", address ";
            crashTextWriter.hex(accessAddress);
        }
        crashTextWriter << "\n" << aboutText.data() << "\n\nStack (module+offset):\n";

        static void* frames[48];
        const auto count = RtlCaptureStackBackTrace(0, 48, frames, nullptr);
        for (USHORT i = 0; i < count; ++i)
        {
            crashTextWriter << " ";
            crashTextWriter.number(i) << " ";
            writeModuleAndOffset(crashTextWriter, reinterpret_cast<std::uintptr_t>(frames[i]));
            crashTextWriter << "\n";
        }

        stepsTextWriter.reset(stepsTextBuf, sizeof(stepsTextBuf));
        writeStepsLockFree(stepsTextWriter);

        crashTextWriter << "\nWhat TOYS last did (oldest first, ms since 1970):\n" << stepsTextBuf;

        writeFileAllWin(txtPathBuf, crashTextBuf, crashTextWriter.used);

        const size_t jsonLen = formatCrashJson(crashJsonBuf, sizeof(crashJsonBuf),
                                               currentDetailsSnapshot(), stepsTextBuf, crashTextBuf);
        if (jsonLen > 0 && writeFileAllWin(jsonPathBuf, crashJsonBuf, jsonLen))
            spawnAutoSenderWin(jsonPathBuf, txtPathBuf);
    }

    LONG CALLBACK onException(EXCEPTION_POINTERS* info)
    {
        const auto* record = info != nullptr ? info->ExceptionRecord : nullptr;
        if (record == nullptr)
            return EXCEPTION_CONTINUE_SEARCH;

        const auto* name = exceptionName(record->ExceptionCode);
        const auto address = reinterpret_cast<std::uintptr_t>(record->ExceptionAddress);

        if (name != nullptr && isOurs(address))
        {
            const auto access = record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2
                                    ? static_cast<std::uintptr_t>(record->ExceptionInformation[1])
                                    : 0;
            writeReport(name, address, access);
        }

        return EXCEPTION_CONTINUE_SEARCH;
    }

    void __cdecl onAbort(int)
    {
        writeReport("abort()", 0, 0);
        std::signal(SIGABRT, previousAbort != nullptr ? previousAbort : SIG_DFL);
        std::raise(SIGABRT);
    }

    void installHandlers() noexcept
    {
        HMODULE module = nullptr;
        if (! GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                 reinterpret_cast<LPCSTR>(&installHandlers), &module) || module == nullptr)
            return;

        const auto base = reinterpret_cast<std::uintptr_t>(module);
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + static_cast<std::uintptr_t>(dos->e_lfanew));
        moduleStart = base;
        moduleEnd = base + nt->OptionalHeader.SizeOfImage;
        processId = GetCurrentProcessId();

        vectoredHandler = AddVectoredExceptionHandler(0, onException);
        previousAbort = std::signal(SIGABRT, onAbort);
        abortInstalled = previousAbort != SIG_ERR;
    }

    void removeHandlers() noexcept
    {
        if (vectoredHandler != nullptr)
            RemoveVectoredExceptionHandler(vectoredHandler);
        vectoredHandler = nullptr;

        if (abortInstalled)
        {
            const auto current = std::signal(SIGABRT, previousAbort);
            if (current != onAbort && current != SIG_ERR)
                std::signal(SIGABRT, current);
        }
        abortInstalled = false;
    }

    struct Remover
    {
        ~Remover()
        {
            if (installed.load())
                removeHandlers();
        }
    };

    Remover remover;

    //==========================================================================
   #else

    constexpr std::array<int, 5> fatalSignals { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
    std::array<struct sigaction, fatalSignals.size()> previous {};
    std::array<bool, fatalSignals.size()> replaced {};

    const char* signalName(int sig) noexcept
    {
        switch (sig)
        {
            case SIGSEGV: return "signal 11 (SIGSEGV, bad memory access)";
            case SIGBUS:  return "SIGBUS (bad memory access)";
            case SIGILL:  return "SIGILL (illegal instruction)";
            case SIGFPE:  return "SIGFPE (arithmetic error)";
            case SIGABRT: return "SIGABRT (abort)";
            default:      return "a fatal signal";
        }
    }

    void writeFrame(BufferWriter& out, void* frame) noexcept
    {
        const auto address = reinterpret_cast<std::uintptr_t>(frame);
        if (isOurs(address) && address >= moduleBase)
        {
            out << "TOYS+";
            out.hex(address - moduleBase);
        }
        else
        {
            out.hex(address);
        }
    }

    bool writeFileAllPosix(const char* path, const char* data, size_t len) noexcept
    {
        const int fd = ::open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0)
            return false;

        size_t done = 0;
        while (done < len)
        {
            const auto n = ::write(fd, data + done, len - done);
            if (n < 0)
            {
                if (errno == EINTR)
                    continue;
                break;
            }
            if (n == 0)
                break;
            done += static_cast<size_t>(n);
        }
        ::close(fd);
        return done == len;
    }

    void spawnAutoSenderPosix(const char* jsonPath, const char* txtPath) noexcept
    {
       #if TOYS_AUTO_CRASH_REPORT
        if (reportUrl[0] == '\0')
            return;

        const pid_t pid = ::fork();
        if (pid == 0)
        {
            const pid_t grand = ::fork();
            if (grand == 0)
            {
                const char* shArgs[] = {
                    "/bin/sh",
                    "-c",
                    "/usr/bin/curl -fsS --max-time 8 -H 'Content-Type: application/json' "
                    "--data-binary \"@$1\" \"$3\" >/dev/null 2>&1 && rm -f \"$1\" \"$2\"",
                    "sh",
                    jsonPath,
                    txtPath,
                    reportUrl.data(),
                    nullptr
                };
                ::execv("/bin/sh", const_cast<char* const*>(shArgs));
                ::_exit(127);
            }
            ::_exit(0);
        }
        else if (pid > 0)
        {
            int status = 0;
            ::waitpid(pid, &status, 0);
        }
       #else
        (void) jsonPath;
        (void) txtPath;
       #endif
    }

    bool putBack(int sig) noexcept
    {
        for (size_t i = 0; i < fatalSignals.size(); ++i)
        {
            if (fatalSignals[i] == sig && replaced[i])
            {
                sigaction(sig, &previous[i], nullptr);
                return (previous[i].sa_flags & SA_SIGINFO) == 0 && previous[i].sa_handler == SIG_DFL;
            }
        }
        return true;
    }

    void onSignal(int sig, siginfo_t* info, void*)
    {
        void* frames[64];
        const auto count = backtrace(frames, 64);

        int first = 0;
        while (first < count && isOurs(reinterpret_cast<std::uintptr_t>(frames[first])))
            ++first;

        bool ours = false;
        for (int i = first; i < count && ! ours; ++i)
            ours = isOurs(reinterpret_cast<std::uintptr_t>(frames[i]));

        if (ours && ! writing.exchange(true))
        {
            const auto epoch = static_cast<std::uint64_t>(std::time(nullptr));
            buildReportPath(txtPathBuf, sizeof(txtPathBuf), epoch, ".txt");
            buildReportPath(jsonPathBuf, sizeof(jsonPathBuf), epoch, ".json");

            crashTextWriter.reset(crashTextBuf, sizeof(crashTextBuf));
            crashTextWriter << "TOYS crashed: " << signalName(sig);
            if (info != nullptr && sig != SIGABRT)
            {
                crashTextWriter << ", address ";
                crashTextWriter.hex(reinterpret_cast<std::uintptr_t>(info->si_addr));
            }
            crashTextWriter << "\n" << aboutText.data() << "\n\nStack (module+offset):\n";

            for (int i = first; i < count; ++i)
            {
                crashTextWriter << " ";
                crashTextWriter.number(static_cast<std::uint64_t>(i - first)) << " ";
                writeFrame(crashTextWriter, frames[i]);
                crashTextWriter << "\n";
            }

            stepsTextWriter.reset(stepsTextBuf, sizeof(stepsTextBuf));
            writeStepsLockFree(stepsTextWriter);

            crashTextWriter << "\nWhat TOYS last did (oldest first, ms since 1970):\n" << stepsTextBuf;

            writeFileAllPosix(txtPathBuf, crashTextBuf, crashTextWriter.used);

            const size_t jsonLen = formatCrashJson(crashJsonBuf, sizeof(crashJsonBuf),
                                                   currentDetailsSnapshot(), stepsTextBuf, crashTextBuf);
            if (jsonLen > 0 && writeFileAllPosix(jsonPathBuf, crashJsonBuf, jsonLen))
                spawnAutoSenderPosix(jsonPathBuf, txtPathBuf);
        }

        const bool ends = putBack(sig);
        const auto code = info != nullptr ? info->si_code : 0;
        const bool caused = sig != SIGABRT && code > 0 && code < 0x100;

        if (ends || ! caused)
            std::raise(sig);
    }

    void recordModuleRanges(const void* base, std::uintptr_t self) noexcept
    {
        moduleRangeCount = 0;

       #if defined(__linux__)
        struct PhdrSearch
        {
            std::uintptr_t self;
            std::array<AddressRange, 8>* ranges;
            size_t* count;
        };

        PhdrSearch search { self, &moduleRanges, &moduleRangeCount };

        dl_iterate_phdr([](struct dl_phdr_info* phdrInfo, size_t, void* data) -> int
        {
            auto* ctx = static_cast<PhdrSearch*>(data);
            bool containsSelf = false;

            for (ElfW(Half) i = 0; i < phdrInfo->dlpi_phnum; ++i)
            {
                const auto& ph = phdrInfo->dlpi_phdr[i];
                if (ph.p_type != PT_LOAD || (ph.p_flags & PF_X) == 0 || ph.p_memsz == 0)
                    continue;

                const auto start = static_cast<std::uintptr_t>(phdrInfo->dlpi_addr + ph.p_vaddr);
                const auto end = start + static_cast<std::uintptr_t>(ph.p_memsz);

                if (ctx->self >= start && ctx->self < end)
                {
                    containsSelf = true;
                    break;
                }
            }

            if (! containsSelf)
                return 0;

            for (ElfW(Half) i = 0; i < phdrInfo->dlpi_phnum && *ctx->count < ctx->ranges->size(); ++i)
            {
                const auto& ph = phdrInfo->dlpi_phdr[i];
                if (ph.p_type != PT_LOAD || (ph.p_flags & PF_X) == 0 || ph.p_memsz == 0)
                    continue;

                const auto start = static_cast<std::uintptr_t>(phdrInfo->dlpi_addr + ph.p_vaddr);
                const auto end = start + static_cast<std::uintptr_t>(ph.p_memsz);
                (*ctx->ranges)[(*ctx->count)++] = { start, end };
            }

            return 1;
        }, &search);
        (void) base;
       #elif defined(__APPLE__)
        const auto imageCount = _dyld_image_count();

        for (uint32_t i = 0; i < imageCount; ++i)
        {
            const auto* header = _dyld_get_image_header(i);
            if (header != base || header->magic != MH_MAGIC_64)
                continue;

            const auto slide = _dyld_get_image_vmaddr_slide(i);
            const auto* header64 = reinterpret_cast<const struct mach_header_64*>(header);
            const auto* cursor = reinterpret_cast<const std::uint8_t*>(header64 + 1);
            const auto* end = cursor + header64->sizeofcmds;

            for (uint32_t cmd = 0; cmd < header64->ncmds && cursor + sizeof(struct load_command) <= end; ++cmd)
            {
                const auto* lc = reinterpret_cast<const struct load_command*>(cursor);
                if (lc->cmdsize < sizeof(struct load_command) || cursor + lc->cmdsize > end)
                    break;

                if (lc->cmd == LC_SEGMENT_64 && lc->cmdsize >= sizeof(struct segment_command_64))
                {
                    const auto* seg = reinterpret_cast<const struct segment_command_64*>(cursor);
                    if ((seg->initprot & VM_PROT_EXECUTE) != 0 && seg->vmsize > 0 && moduleRangeCount < moduleRanges.size())
                    {
                        const auto start = static_cast<std::uintptr_t>(seg->vmaddr) + static_cast<std::uintptr_t>(slide);
                        moduleRanges[moduleRangeCount++] = { start, start + static_cast<std::uintptr_t>(seg->vmsize) };
                    }
                }

                cursor += lc->cmdsize;
            }

            break;
        }
        (void) self;
       #else
        (void) base;
        (void) self;
       #endif
    }

    void installHandlers() noexcept
    {
        Dl_info info {};
        if (dladdr(reinterpret_cast<void*>(&installHandlers), &info) == 0 || info.dli_fbase == nullptr)
            return;

        moduleBase = reinterpret_cast<std::uintptr_t>(info.dli_fbase);
        recordModuleRanges(info.dli_fbase, reinterpret_cast<std::uintptr_t>(reinterpret_cast<void*>(&installHandlers)));

        if (moduleRangeCount == 0)
            return;

        processId = static_cast<std::uint64_t>(getpid());

        // Pin module in memory so chained signal handlers never jump into unmapped code.
        dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE);

        // Warm up libunwind before any crash in malloc.
        void* warm[1];
        backtrace(warm, 1);

        for (size_t i = 0; i < fatalSignals.size(); ++i)
        {
            struct sigaction action {};
            action.sa_sigaction = onSignal;
            action.sa_flags = SA_SIGINFO | SA_ONSTACK;
            sigemptyset(&action.sa_mask);
            replaced[i] = sigaction(fatalSignals[i], &action, &previous[i]) == 0;
        }
    }

   #endif

    void pruneOldReports(const juce::File& folder, const juce::String& pattern, int keep)
    {
        auto files = folder.findChildFiles(juce::File::findFiles, false, pattern);
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
                  { return a.getLastModificationTime() > b.getLastModificationTime(); });
        for (int i = keep; i < files.size(); ++i)
            files.getReference(i).deleteFile();
    }

    bool atomicRenameNoOverwrite(const juce::File& src, const juce::File& dst) noexcept
    {
       #if JUCE_WINDOWS
        const auto srcW = src.getFullPathName().toWideCharPointer();
        const auto dstW = dst.getFullPathName().toWideCharPointer();
        return MoveFileW(srcW, dstW) != 0;
       #else
        return ::rename(src.getFullPathName().toRawUTF8(), dst.getFullPathName().toRawUTF8()) == 0;
       #endif
    }
} // namespace

//==============================================================================
juce::File defaultFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile("Library/Application Support/Toys/CrashReports");
   #elif JUCE_WINDOWS
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Toys")
        .getChildFile("CrashReports");
   #else
    const auto xdg = juce::SystemStats::getEnvironmentVariable("XDG_DATA_HOME", {});
    if (xdg.isNotEmpty())
        return juce::File(xdg).getChildFile("Toys/CrashReports");
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile(".local/share/Toys/CrashReports");
   #endif
}

juce::String scrubHomePath(const juce::String& path)
{
    if (path.isEmpty())
        return {};

    auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory).getFullPathName();
    while (home.length() > 1 && (home.endsWithChar('/') || home.endsWithChar('\\')))
        home = home.dropLastCharacters(1);

   #if JUCE_WINDOWS
    const bool homeCaseInsensitive = true;
   #else
    const bool homeCaseInsensitive = false;
   #endif

    juce::String result;
    result.preallocateBytes(static_cast<size_t>(path.getNumBytesAsUTF8() + 8));

    const int n = path.length();
    int i = 0;

    while (i < n)
    {
        const bool atBoundary = (i == 0) || isPrefixBoundary(path[i - 1]);

        if (atBoundary)
        {
            int homeLen = 0;
            if (matchHomeDir(path, i, home, homeCaseInsensitive, homeLen))
            {
                result << "~";
                i += homeLen;
                if (i < n && (path[i] == '/' || path[i] == '\\'))
                {
                    result << "/";
                    ++i;
                }
                continue;
            }

            // Generic /Users/<name> and /home/<name>
            int prefixLen = 0;
            if (matchAsciiLiteral(path, i, "/Users/", false))
                prefixLen = 7;
            else if (matchAsciiLiteral(path, i, "/home/", false))
                prefixLen = 6;

            if (prefixLen > 0)
            {
                int j = i + prefixLen;
                while (j < n && ! isUserEndDelimiter(path[j]))
                    ++j;
                if (j > i + prefixLen)
                {
                    result << "~";
                    if (j < n && (path[j] == '/' || path[j] == '\\'))
                    {
                        result << "/";
                        ++j;
                    }
                    i = j;
                    continue;
                }
            }

            // Generic <drive>:\Users\<name> or <drive>:/Users/<name>
            if (i + 9 <= n && isAsciiLetter(path[i]) && path[i + 1] == ':'
                && (path[i + 2] == '\\' || path[i + 2] == '/')
                && matchAsciiLiteral(path, i + 3, "Users", true)
                && (path[i + 8] == '\\' || path[i + 8] == '/'))
            {
                int j = i + 9;
                while (j < n && ! isUserEndDelimiter(path[j]))
                    ++j;
                if (j > i + 9)
                {
                    result << "~";
                    if (j < n && (path[j] == '/' || path[j] == '\\'))
                    {
                        result << "/";
                        ++j;
                    }
                    i = j;
                    continue;
                }
            }
        }

        result << path[i];
        ++i;
    }

    return result;
}

size_t formatCrashJson(char* out,
                       size_t cap,
                       const char* details,
                       const char* stepsText,
                       const char* crashText) noexcept
{
    if (out == nullptr || cap == 0)
        return 0;

    if (cap == 1)
    {
        out[0] = '\0';
        return 0;
    }

    constexpr const char* prefix = "{\"kind\":\"crash\",\"source\":\"native\",\"description\":\"Automatic crash report\",\"details\":\"";
    constexpr const char* midSteps = "\",\"steps\":\"";
    constexpr const char* midCrash = "\",\"crash\":\"";
    constexpr const char* suffix = "\"}";

    const size_t reserveStepsAndTail = std::strlen(midSteps) + std::strlen(midCrash) + std::strlen(suffix);
    const size_t reserveCrashAndTail = std::strlen(midCrash) + std::strlen(suffix);
    const size_t reserveTail = std::strlen(suffix);

    JsonWriter w { out, cap, 0 };
    w.putLiteral(prefix, reserveStepsAndTail);
    w.putEscapedContent(details, reserveStepsAndTail);
    w.putLiteral(midSteps, reserveCrashAndTail);
    w.putEscapedContent(stepsText, reserveCrashAndTail);
    w.putLiteral(midCrash, reserveTail);
    w.putEscapedContent(crashText, reserveTail);
    w.putLiteral(suffix, 0);
    out[w.used] = '\0';
    return w.used;
}

void install(const juce::File& folder, const juce::String& about)
{
    if (installed.exchange(true))
        return;

    folder.createDirectory();
    const auto path = folder.getFullPathName() + juce::File::getSeparatorString();
    copyText(folderPath.data(), folderPath.size(), path.toRawUTF8());
    copyText(aboutText.data(), aboutText.size(), about.toRawUTF8());

    auto server = buildInfo::reportServer();
    while (server.endsWithChar('/'))
        server = server.dropLastCharacters(1);
    if (server.isNotEmpty() && buildInfo::autoCrashReportEnabled())
        copyText(reportUrl.data(), reportUrl.size(), (server + "/v1/report").toRawUTF8());
    else
        reportUrl[0] = '\0';

    pruneOldReports(folder, "crash-*.txt", 10);
    pruneOldReports(folder, "crash-*.json", 10);

    installHandlers();
}

void updateStateSnapshot(const juce::String& snapshot)
{
    const std::lock_guard lock(snapshotWriteLock);
    const int current = activeSnapshotSlot.load(std::memory_order_relaxed);
    const int next = 1 - (current & 1);
    auto& slot = snapshotSlots[static_cast<size_t>(next)];
    copyText(slot.data(), slot.size(), snapshot.toRawUTF8());
    slot[slot.size() - 1] = '\0';
    activeSnapshotSlot.store(next, std::memory_order_release);
}

bool isInstalled() noexcept
{
    return installed.load(std::memory_order_acquire);
}

void step(const juce::String& what)
{
    const std::lock_guard lock(stepsLock);
    const auto index = nextStep.fetch_add(1, std::memory_order_relaxed) % stepCount;
    auto& s = steps[index];
    s.when.store(0, std::memory_order_release);
    copyText(s.text.data(), s.text.size(), what.replaceCharacters("\r\n", "  ").toRawUTF8());
    s.when.store(juce::Time::currentTimeMillis(), std::memory_order_release);
}

juce::String recentSteps()
{
    const std::lock_guard lock(stepsLock);
    juce::StringArray lines;
    const auto end = nextStep.load(std::memory_order_acquire);

    for (std::uint32_t i = end > stepCount ? end - stepCount : 0; i < end; ++i)
    {
        const auto& s = steps[i % stepCount];
        const auto when = s.when.load(std::memory_order_acquire);
        if (when == 0)
            continue;
        lines.add(juce::Time(when).formatted("%H:%M:%S") + " " + juce::String::fromUTF8(s.text.data()));
    }

    return lines.joinIntoString("\n");
}

std::optional<PendingCrash> claimPending(const juce::File& folder)
{
    if (! folder.isDirectory())
        return std::nullopt;

    auto files = folder.findChildFiles(juce::File::findFiles, false, "crash-*.json");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
              { return a.getFileName() > b.getFileName(); });

    for (const auto& jsonFile : files)
    {
        const auto sendingFile = jsonFile.withFileExtension(".sending");
        if (! atomicRenameNoOverwrite(jsonFile, sendingFile))
            continue;

        const auto txtFile = jsonFile.withFileExtension(".txt");
        const auto jsonText = sendingFile.loadFileAsString();
        if (jsonText.isEmpty())
        {
            sendingFile.deleteFile();
            continue;
        }

        return PendingCrash { sendingFile, txtFile, jsonText };
    }

    return std::nullopt;
}

void completeClaim(const PendingCrash& claim, bool delivered)
{
    if (delivered)
    {
        claim.sendingFile.deleteFile();
        if (claim.txtFile.existsAsFile())
            claim.txtFile.deleteFile();
    }
    else if (claim.sendingFile.existsAsFile())
    {
        const auto jsonFile = claim.sendingFile.withFileExtension(".json");
        if (! jsonFile.existsAsFile())
            atomicRenameNoOverwrite(claim.sendingFile, jsonFile);
    }
}

} // namespace toys::crashReports
