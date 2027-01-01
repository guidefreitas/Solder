// Runs a command line program without a window and without a shell, and reads what it prints. JUCE's own ChildProcess can't give a
// program its input or a folder to work in.
#pragma once
#include <atomic>
#include <string>
#include <vector>

class Program
{
public:
    ~Program() { finish(); }
    /** The first line of args is the program's full path. input is all it gets to read. folder has to exist. */
    bool start (const std::vector<std::string>& args, const std::string& folder, const std::string& input);
    /** Waits for output. 0: there's no more, or stop was called. */
    int read (char* to, int most, const std::atomic<bool>& stop);
    /** Ends the program if it's still going, and returns its exit code. */
    int finish();
    std::string complaints() const { return errors; }       // what it said on the error stream, after finish()

    /** Looks for a program where the system and the usual installers put them. An app on a Mac doesn't know the Terminal's PATH. Empty when it isn't there. */
    static std::string find (const std::string& name);
private:
    std::string errors, errorFile; int code = -1; bool running = false;
   #if defined (_WIN32)
    void *process = nullptr, *out = nullptr, *job = nullptr;
   #else
    int pid = -1, out = -1;
   #endif
};
