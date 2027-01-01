// No JUCE here: the names in Microsoft's headers clash with its own
#include "Program.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#if defined (_WIN32)
 #define WIN32_LEAN_AND_MEAN 1
 #define NOMINMAX 1
 #include <windows.h>
#else
 #include <cerrno>
 #include <csignal>
 #include <fcntl.h>
 #include <poll.h>
 #include <sys/wait.h>
 #include <unistd.h>
 #if defined (__APPLE__)
  #include <crt_externs.h>
  #define environ (*_NSGetEnviron())        // a plugin can't see the variable itself
 #else
  extern char** environ;
 #endif
#endif
namespace fs = std::filesystem;

static std::string readAndDelete (const fs::path& p) { std::string s; { std::ifstream f (p, std::ios::binary); s.assign (std::istreambuf_iterator<char> (f), {}); } std::error_code e; fs::remove (p, e); return s.substr (0, 4000); }

#if defined (_WIN32)
static std::wstring wide (const std::string& s) { std::wstring w ((size_t) MultiByteToWideChar (CP_UTF8, 0, s.data(), (int) s.size(), nullptr, 0), L'\0'); MultiByteToWideChar (CP_UTF8, 0, s.data(), (int) s.size(), w.data(), (int) w.size()); return w; }
static std::string narrow (const std::wstring& w) { std::string s ((size_t) WideCharToMultiByte (CP_UTF8, 0, w.data(), (int) w.size(), nullptr, 0, nullptr, nullptr), '\0'); WideCharToMultiByte (CP_UTF8, 0, w.data(), (int) w.size(), s.data(), (int) s.size(), nullptr, nullptr); return s; }
static std::wstring variable (const wchar_t* n) { wchar_t b[32768]; const auto k = GetEnvironmentVariableW (n, b, 32768); return k > 0 && k < 32768 ? std::wstring (b, k) : std::wstring(); }

std::string Program::find (const std::string& name)
{
    std::vector<fs::path> places; if (const auto h = variable (L"USERPROFILE"); ! h.empty()) places.push_back (fs::path (h) / ".local" / "bin"); if (const auto a = variable (L"APPDATA"); ! a.empty()) places.push_back (fs::path (a) / "npm"); if (const auto l = variable (L"LOCALAPPDATA"); ! l.empty()) places.push_back (fs::path (l) / "Microsoft" / "WinGet" / "Links");
    const auto path = variable (L"PATH"); for (size_t a = 0; a < path.size();) { auto b = path.find (L';', a); if (b == std::wstring::npos) b = path.size(); if (b > a) places.push_back (fs::path (path.substr (a, b - a))); a = b + 1; }
    std::error_code e; for (auto& p : places) for (auto* x : { ".exe", ".cmd" }) { const auto f = p / (name + x); if (f.is_absolute() && fs::is_regular_file (f, e)) return narrow (f.wstring()); } return {};
}
bool Program::start (const std::vector<std::string>& args, const std::string& folder, const std::string& input)
{
    finish(); errors.clear(); code = -1; const fs::path dir (wide (folder)); const auto mark = std::to_wstring (GetCurrentProcessId()) + L"-" + std::to_wstring (GetCurrentThreadId()); const auto in = dir / (L"in-" + mark), err = dir / (L"err-" + mark); errorFile = narrow (err.wstring());
    { std::ofstream f (in, std::ios::binary | std::ios::trunc); f << input; if (! f) return false; }
    SECURITY_ATTRIBUTES sa { sizeof (sa), nullptr, TRUE }; HANDLE r = nullptr, w = nullptr; if (! CreatePipe (&r, &w, &sa, 0)) return false; SetHandleInformation (r, HANDLE_FLAG_INHERIT, 0);
    HANDLE i = CreateFileW (in.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ | FILE_SHARE_DELETE, &sa, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, nullptr), o = CreateFileW (err.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, 0, nullptr);
    std::wstring line; for (auto& a : args) { if (! line.empty()) line += L' '; const auto x = wide (a); line += x.empty() || x.find_first_of (L" \t") != std::wstring::npos ? L"\"" + x + L"\"" : x; }        // the callers' arguments hold no quotes
    STARTUPINFOW s {}; s.cb = sizeof (s); s.dwFlags = STARTF_USESTDHANDLES; s.hStdInput = i; s.hStdOutput = w; s.hStdError = o; PROCESS_INFORMATION p {};
    const bool ok = i != INVALID_HANDLE_VALUE && o != INVALID_HANDLE_VALUE && CreateProcessW (nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, dir.c_str(), &s, &p);
    CloseHandle (w); if (i != INVALID_HANDLE_VALUE) CloseHandle (i); if (o != INVALID_HANDLE_VALUE) CloseHandle (o); if (! ok) { CloseHandle (r); errors = readAndDelete (err); return false; }
    HANDLE j = CreateJobObjectW (nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l {}; l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject (j, JobObjectExtendedLimitInformation, &l, sizeof (l)); AssignProcessToJobObject (j, p.hProcess);        // what it starts itself ends with it
    ResumeThread (p.hThread); CloseHandle (p.hThread); process = p.hProcess; out = r; job = j; running = true; return true;
}
int Program::read (char* to, int most, const std::atomic<bool>& stop)
{
    if (! running) return 0;
    for (;;)
    {
        DWORD there = 0, n = 0; if (stop || ! PeekNamedPipe (out, nullptr, 0, nullptr, &there, nullptr)) return 0;
        if (there > 0) return ReadFile (out, to, std::min (there, (DWORD) most), &n, nullptr) ? (int) n : 0; Sleep (20);
    }
}
int Program::finish()
{
    if (! running) return code; running = false; if (WaitForSingleObject (process, 300) != WAIT_OBJECT_0) TerminateJobObject (job, 1); WaitForSingleObject (process, 3000); DWORD c = 1; GetExitCodeProcess (process, &c); code = (int) c;
    CloseHandle (out); CloseHandle (job); CloseHandle (process); out = job = process = nullptr; errors = readAndDelete (fs::path (wide (errorFile))); return code;
}

#else
static std::string variable (const char* n) { const char* v = std::getenv (n); return v != nullptr ? v : ""; }

std::string Program::find (const std::string& name)
{
    std::vector<fs::path> places; const auto path = variable ("PATH"); for (size_t a = 0; a < path.size();) { auto b = path.find (':', a); if (b == std::string::npos) b = path.size(); if (b > a) places.emplace_back (path.substr (a, b - a)); a = b + 1; }
    std::error_code e; const fs::path home (variable ("HOME")); for (auto* p : { ".local/bin", ".claude/local", ".npm-global/bin", ".bun/bin", ".volta/bin" }) places.push_back (home / p); places.insert (places.end(), { "/opt/homebrew/bin", "/usr/local/bin", "/home/linuxbrew/.linuxbrew/bin" });
    std::vector<fs::path> nodes; for (fs::directory_iterator i (home / ".nvm/versions/node", e), end; ! e && i != end; i.increment (e)) nodes.push_back (i->path() / "bin"); std::sort (nodes.rbegin(), nodes.rend()); places.insert (places.end(), nodes.begin(), nodes.end());
    for (auto& p : places) { const auto f = p / name; if (f.is_absolute() && fs::is_regular_file (f, e) && access (f.c_str(), X_OK) == 0) return f.string(); } return {};
}
bool Program::start (const std::vector<std::string>& args, const std::string& folder, const std::string& input)
{
    finish(); errors.clear(); code = -1; if (args.empty()) return false;
    auto file = [&] (const char* n, std::string& path) { path = (fs::path (folder) / n).string() + "XXXXXX"; const int f = mkstemp (path.data()); if (f >= 0) fcntl (f, F_SETFD, FD_CLOEXEC); return f; };        // only this user can read it
    std::string inFile; const int in = file ("in-", inFile), err = file ("err-", errorFile); int p[2] { -1, -1 }; bool ok = in >= 0 && err >= 0 && pipe (p) == 0; if (in >= 0) unlink (inFile.c_str());
    for (size_t at = 0; ok && at < input.size();) { const auto n = ::write (in, input.data() + at, input.size() - at); if (n > 0) at += (size_t) n; else ok = n < 0 && errno == EINTR; } if (ok) { lseek (in, 0, SEEK_SET); fcntl (p[0], F_SETFD, FD_CLOEXEC); fcntl (p[1], F_SETFD, FD_CLOEXEC); }

    // Everything is laid out before the fork: between it and exec a program with other threads may hardly do anything
    std::vector<std::string> env; const auto dir = fs::path (args[0]).parent_path().string(); bool path = false; for (char** v = environ; *v != nullptr; ++v) { std::string s (*v); if (s.rfind ("PATH=", 0) == 0) { s = "PATH=" + dir + ":" + s.substr (5); path = true; } env.push_back (s); } if (! path) env.push_back ("PATH=" + dir + ":/usr/bin:/bin");        // a program installed with Node finds Node next to it
    std::vector<char*> a, v; for (auto& s : args) a.push_back (const_cast<char*> (s.c_str())); a.push_back (nullptr); for (auto& s : env) v.push_back (s.data()); v.push_back (nullptr);
    sigset_t none; sigemptyset (&none); const int files = (int) std::min (4096L, std::max (256L, sysconf (_SC_OPEN_MAX))); pid = ok ? fork() : -1;
    if (pid == 0)
    {
        setpgid (0, 0); for (int s : { SIGPIPE, SIGTERM, SIGINT, SIGCHLD, SIGHUP }) signal (s, SIG_DFL); sigprocmask (SIG_SETMASK, &none, nullptr);
        if (dup2 (in, 0) < 0 || dup2 (p[1], 1) < 0 || dup2 (err, 2) < 0 || chdir (folder.c_str()) != 0) _exit (126); for (int f = 3; f < files; ++f) close (f);        // the host's files and sockets are none of its business
        execve (a[0], a.data(), v.data()); _exit (127);
    }
    if (in >= 0) close (in); if (err >= 0) close (err); if (p[1] >= 0) close (p[1]); if (pid < 0) { if (p[0] >= 0) close (p[0]); if (! errorFile.empty()) readAndDelete (errorFile); return false; }
    setpgid (pid, pid); out = p[0]; running = true; return true;
}
int Program::read (char* to, int most, const std::atomic<bool>& stop)
{
    while (running && ! stop)
    {
        pollfd f { out, POLLIN, 0 }; const int there = poll (&f, 1, 100); if (there == 0 || (there < 0 && errno == EINTR)) continue; if (there < 0) return 0;
        const auto n = ::read (out, to, (size_t) most); if (n < 0 && errno == EINTR) continue; return n > 0 ? (int) n : 0;
    }
    return 0;
}
int Program::finish()
{
    if (! running) return code; running = false; int s = 0, got = 0;
    for (int i = 0; i < 300 && got == 0; ++i) { got = waitpid (pid, &s, WNOHANG); if (got < 0 && errno == EINTR) got = 0; if (got != 0) break; if (i == 30) kill (-pid, SIGTERM); usleep (10000); }        // a moment to leave by itself, then a request, then the end
    if (got == 0) { kill (-pid, SIGKILL); while ((got = waitpid (pid, &s, 0)) < 0 && errno == EINTR) {} }
    code = got < 0 ? 0 : WIFEXITED (s) ? WEXITSTATUS (s) : 128 + WTERMSIG (s); close (out); out = pid = -1; errors = readAndDelete (errorFile); return code;
}
#endif
