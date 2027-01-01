// Where API keys are kept: the Mac's keychain, the Windows Credential Manager, and on Linux a file that only its owner can read.
// Never in projects, circuits, rigs or settings.
#pragma once
#include <string>

namespace keys
{
    /** The computer may ask the player for permission, so load() must not be called where it could hold up the sound or the window. */
    std::string load (const std::string& account);
    bool has (const std::string& account);                 // without asking anybody
    bool save (const std::string& account, const std::string& secret);
    void forget (const std::string& account);
    /** When set, keys are files in this folder on every system. For tests. */
    std::string& folder();
}
