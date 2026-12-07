#include <kr/platform/crash_handler.hpp>

#include <kr/core/version.hpp>

#if defined(_WIN64) && defined(__x86_64__)

#include <fcntl.h>
#include <io.h>
#include <windows.h>

#include <atomic>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <exception>

namespace kr::platform {

    namespace {

        // Everything the handler touches is static: after a crash the heap may be corrupt.
        constexpr std::size_t kReportSize = 64 * 1024;
        constexpr std::size_t kRingSize = 16 * 1024;
        constexpr int kMaxFrames = 64;
        constexpr std::uint64_t kExeLinkBase = 0x140000000; // ld's default image base for a 64-bit exe

        wchar_t g_logPath[1024];
        char g_report[kReportSize];
        std::size_t g_reportLength = 0;
        std::atomic_flag g_crashing = ATOMIC_FLAG_INIT;

        char g_ring[kRingSize];
        std::atomic<std::size_t> g_ringTotal{0};
        std::atomic<bool> g_teeActive{false};

        void put(const char* text) {
            for (; *text != '\0' && g_reportLength < kReportSize; ++text) {
                g_report[g_reportLength++] = *text;
            }
        }

        void putChar(char c) {
            if (g_reportLength < kReportSize) {
                g_report[g_reportLength++] = c;
            }
        }

        void putHex(std::uint64_t value) {
            put("0x");
            bool started = false;
            for (int shift = 60; shift >= 0; shift -= 4) {
                const auto digit = static_cast<unsigned>((value >> shift) & 0xF);
                if (digit != 0 || started || shift == 0) {
                    putChar("0123456789abcdef"[digit]);
                    started = true;
                }
            }
        }

        void putDec(std::uint64_t value) {
            char digits[20];
            int count = 0;
            do {
                digits[count++] = static_cast<char>('0' + value % 10);
                value /= 10;
            } while (value != 0);
            while (count > 0) {
                putChar(digits[--count]);
            }
        }

        void putWide(const wchar_t* text) {
            char narrow[512];
            const int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, narrow,
                                                   static_cast<int>(sizeof narrow), nullptr, nullptr);
            if (length > 0) {
                put(narrow);
            }
        }

        const IMAGE_NT_HEADERS* ntHeaders(const void* base) {
            const auto* dos = static_cast<const IMAGE_DOS_HEADER*>(base);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
                return nullptr;
            }
            const auto* nt =
                reinterpret_cast<const IMAGE_NT_HEADERS*>(static_cast<const char*>(base) + dos->e_lfanew);
            return nt->Signature == IMAGE_NT_SIGNATURE ? nt : nullptr;
        }

        // "module+0xRVA", and for the exe " a2l=0xADDR", the address addr2line expects (the linker's image
        // base plus the RVA; the header of the loaded image has the base rewritten by ASLR, so it is a
        // constant). A caller frame holds a return address; one byte back stays inside the call, which
        // matters after a noreturn call such as abort.
        void putFrame(int index, std::uint64_t pc) {
            const std::uint64_t lookup = index == 0 ? pc : pc - 1;
            putChar('#');
            putDec(static_cast<std::uint64_t>(index));
            put(" ");
            HMODULE module = nullptr;
            const bool found = GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                                      GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                                  reinterpret_cast<LPCWSTR>(lookup), &module) != 0;
            if (!found) {
                put("?+");
                putHex(lookup);
                putChar('\n');
                return;
            }
            wchar_t path[MAX_PATH];
            const DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
            const wchar_t* name = path;
            for (DWORD i = 0; i < length; ++i) {
                if (path[i] == L'\\' || path[i] == L'/') {
                    name = path + i + 1;
                }
            }
            if (length == 0) {
                name = L"?";
            } else if (length >= MAX_PATH) {
                path[MAX_PATH - 1] = L'\0';
            }
            putWide(name);
            put("+");
            const std::uint64_t rva = lookup - reinterpret_cast<std::uint64_t>(module);
            putHex(rva);
            if (module == GetModuleHandleW(nullptr)) {
                put(" a2l=");
                putHex(kExeLinkBase + rva);
            }
            putChar('\n');
        }

        void walkStack(CONTEXT context) {
            for (int index = 0; index < kMaxFrames; ++index) {
                const std::uint64_t pc = context.Rip;
                if (pc == 0) {
                    break;
                }
                putFrame(index, pc);
                DWORD64 imageBase = 0;
                RUNTIME_FUNCTION* entry = RtlLookupFunctionEntry(pc, &imageBase, nullptr);
                if (entry == nullptr) {
                    // A leaf function: the return address is on top of the stack.
                    context.Rip = *reinterpret_cast<const DWORD64*>(context.Rsp);
                    context.Rsp += 8;
                } else {
                    void* handlerData = nullptr;
                    DWORD64 establisher = 0;
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, pc, entry, &context, &handlerData,
                                     &establisher, nullptr);
                }
            }
        }

        void putHeader(const char* reason) {
            SYSTEMTIME now;
            GetSystemTime(&now);
            put("==== crash ");
            putDec(now.wYear);
            putChar('-');
            if (now.wMonth < 10)
                putChar('0');
            putDec(now.wMonth);
            putChar('-');
            if (now.wDay < 10)
                putChar('0');
            putDec(now.wDay);
            putChar(' ');
            if (now.wHour < 10)
                putChar('0');
            putDec(now.wHour);
            putChar(':');
            if (now.wMinute < 10)
                putChar('0');
            putDec(now.wMinute);
            putChar(':');
            if (now.wSecond < 10)
                putChar('0');
            putDec(now.wSecond);
            put(" UTC ====\nversion: ");
            put(core::versionLabel());
            put("\nreason: ");
            put(reason);
#ifdef NDEBUG
            put("\nbuild: release (assert compiled out)");
#else
            put("\nbuild: debug");
#endif
            put("\nthread: ");
            putDec(GetCurrentThreadId());
            const HMODULE exe = GetModuleHandleW(nullptr);
            wchar_t path[MAX_PATH];
            if (GetModuleFileNameW(exe, path, MAX_PATH) != 0) {
                put("\nexe: ");
                putWide(path);
            }
            if (const auto* nt = ntHeaders(exe)) {
                put("\nexe base: ");
                putHex(reinterpret_cast<std::uint64_t>(exe));
                put(", timestamp: ");
                putHex(nt->FileHeader.TimeDateStamp);
                put(", image size: ");
                putHex(nt->OptionalHeader.SizeOfImage);
            }
            putChar('\n');
        }

        void putStderrTail() {
            if (!g_teeActive.load()) {
                return;
            }
            const std::size_t total = g_ringTotal.load(std::memory_order_acquire);
            const std::size_t count = total < kRingSize ? total : kRingSize;
            if (count == 0) {
                return;
            }
            put("stderr (last output):\n");
            for (std::size_t i = total - count; i < total; ++i) {
                const char c = g_ring[i % kRingSize];
                if (c != '\r') {
                    putChar(c);
                }
            }
            if (g_reportLength > 0 && g_report[g_reportLength - 1] != '\n') {
                putChar('\n');
            }
        }

        // Writes the report and ends the process; never returns.
        [[noreturn]] void finish(const char* reason, const CONTEXT* context) {
            if (g_crashing.test_and_set()) {
                TerminateProcess(GetCurrentProcess(), 3);
            }
            // The reader thread needs a moment to move the assert text from the pipe into the ring.
            if (g_teeActive.load()) {
                Sleep(100);
            }
            putHeader(reason);
            putStderrTail();
            put("stack (module+rva, exe frames carry a2l = address for addr2line):\n");
            if (context != nullptr) {
                walkStack(*context);
            } else {
                CONTEXT here;
                RtlCaptureContext(&here);
                walkStack(here);
            }
            put("\n");
            const HANDLE file = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file != INVALID_HANDLE_VALUE) {
                DWORD written = 0;
                WriteFile(file, g_report, static_cast<DWORD>(g_reportLength), &written, nullptr);
                FlushFileBuffers(file);
                CloseHandle(file);
            }
            TerminateProcess(GetCurrentProcess(), 3);
            for (;;) {
            }
        }

        LONG WINAPI unhandledFilter(EXCEPTION_POINTERS* info) {
            const EXCEPTION_RECORD& record = *info->ExceptionRecord;
            g_reportLength = 0;
            put("unhandled exception ");
            putHex(record.ExceptionCode);
            put(" at ");
            putHex(reinterpret_cast<std::uint64_t>(record.ExceptionAddress));
            if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2) {
                put(record.ExceptionInformation[0] == 0   ? " (read of "
                    : record.ExceptionInformation[0] == 1 ? " (write to "
                                                          : " (execute of ");
                putHex(record.ExceptionInformation[1]);
                put(")");
            }
            const char* reason = g_report;
            // finish() restarts the buffer, so keep the text in a second static.
            static char reasonCopy[256];
            std::size_t n = 0;
            for (; n + 1 < sizeof reasonCopy && reason[n] != '\0' && n < g_reportLength; ++n) {
                reasonCopy[n] = reason[n];
            }
            reasonCopy[n] = '\0';
            g_reportLength = 0;
            finish(reasonCopy, info->ContextRecord);
        }

        void abortHandler(int) {
            finish("abort (SIGABRT, e.g. a failed assert)", nullptr);
        }
        void terminateHandler() {
            static char reason[512];
            const char* prefix = "std::terminate";
            std::size_t n = 0;
            for (; prefix[n] != '\0'; ++n) {
                reason[n] = prefix[n];
            }
            reason[n] = '\0';
            if (std::current_exception()) {
                try {
                    throw;
                } catch (const std::exception& error) {
                    const char* text = ": unhandled exception: ";
                    for (std::size_t i = 0; text[i] != '\0' && n + 1 < sizeof reason; ++i) {
                        reason[n++] = text[i];
                    }
                    const char* what = error.what();
                    for (std::size_t i = 0; what[i] != '\0' && n + 1 < sizeof reason; ++i) {
                        reason[n++] = what[i];
                    }
                    reason[n] = '\0';
                } catch (...) {
                    const char* text = ": unhandled exception of unknown type";
                    for (std::size_t i = 0; text[i] != '\0' && n + 1 < sizeof reason; ++i) {
                        reason[n++] = text[i];
                    }
                    reason[n] = '\0';
                }
            }
            finish(reason, nullptr);
        }

        struct TeeEnds {
            HANDLE read;
            HANDLE original;
        };

        DWORD WINAPI teeThread(LPVOID parameter) {
            const auto* ends = static_cast<const TeeEnds*>(parameter);
            char chunk[1024];
            for (;;) {
                DWORD count = 0;
                if (ReadFile(ends->read, chunk, sizeof chunk, &count, nullptr) == 0 || count == 0) {
                    return 0;
                }
                DWORD written = 0;
                WriteFile(ends->original, chunk, count, &written, nullptr);
                std::size_t total = g_ringTotal.load(std::memory_order_relaxed);
                for (DWORD i = 0; i < count; ++i) {
                    g_ring[(total + i) % kRingSize] = chunk[i];
                }
                g_ringTotal.store(total + count, std::memory_order_release);
            }
        }

        // Replaces stderr with a pipe whose reader copies to the console and to the ring. Skipped when the
        // process has no usable stderr.
        void teeStderr() {
            static TeeEnds ends;
            const HANDLE stdError = GetStdHandle(STD_ERROR_HANDLE);
            if (stdError == nullptr || stdError == INVALID_HANDLE_VALUE) {
                return;
            }
            // _dup2 below closes the handle behind fd 2, so the reader keeps its own copy.
            HANDLE original = nullptr;
            if (DuplicateHandle(GetCurrentProcess(), stdError, GetCurrentProcess(), &original, 0, FALSE,
                                DUPLICATE_SAME_ACCESS) == 0) {
                return;
            }
            HANDLE readEnd = nullptr;
            HANDLE writeEnd = nullptr;
            if (CreatePipe(&readEnd, &writeEnd, nullptr, 0) == 0) {
                return;
            }
            const int fd = _open_osfhandle(reinterpret_cast<intptr_t>(writeEnd), _O_TEXT);
            if (fd < 0 || _dup2(fd, 2) != 0) {
                CloseHandle(readEnd);
                CloseHandle(writeEnd);
                return;
            }
            SetStdHandle(STD_ERROR_HANDLE, writeEnd);
            ends = {readEnd, original};
            const HANDLE thread = CreateThread(nullptr, 0, teeThread, &ends, 0, nullptr);
            if (thread != nullptr) {
                CloseHandle(thread);
                g_teeActive.store(true);
            }
        }

    }

    void installCrashHandler(const std::filesystem::path& logPath) {
        const std::wstring wide = logPath.wstring();
        if (wide.size() >= sizeof g_logPath / sizeof g_logPath[0]) {
            return;
        }
        for (std::size_t i = 0; i < wide.size(); ++i) {
            g_logPath[i] = wide[i];
        }
        g_logPath[wide.size()] = L'\0';

        // Room for the filter to run after a stack overflow.
        ULONG guarantee = 64 * 1024;
        SetThreadStackGuarantee(&guarantee);
        SetUnhandledExceptionFilter(unhandledFilter);
        std::signal(SIGABRT, abortHandler);
        std::set_terminate(terminateHandler);
        teeStderr();
    }

}

#else

namespace kr::platform {

    void installCrashHandler(const std::filesystem::path&) {
    }

}

#endif
