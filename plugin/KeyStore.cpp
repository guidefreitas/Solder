// No JUCE here: the names in Apple's and Microsoft's headers clash with its own
#include "KeyStore.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#if defined (__APPLE__)
 #include <CoreFoundation/CoreFoundation.h>
 #include <Security/Security.h>
#elif defined (_WIN32)
 #define WIN32_LEAN_AND_MEAN 1
 #define NOMINMAX 1
 #include <windows.h>
 #include <wincred.h>
 #pragma comment (lib, "advapi32.lib")
#endif

namespace keys {

std::string& folder() { static std::string f; return f; }

namespace {
namespace fs = std::filesystem;

// --- Files: Linux, and tests -------------------------------------------------------------------------
fs::path home()
{
    if (! folder().empty()) return fs::path (folder());
    const char* c = std::getenv ("XDG_CONFIG_HOME"); const char* h = std::getenv ("HOME");
    return (c != nullptr && *c != 0 ? fs::path (c) : fs::path (h != nullptr ? h : ".") / ".config") / "Solder" / "keys";
}
std::string loadFile (const std::string& a) { std::ifstream f (home() / a, std::ios::binary); return { std::istreambuf_iterator<char> (f), {} }; }
bool saveFile (const std::string& a, const std::string& s)
{
    std::error_code e; fs::create_directories (home(), e); if (e) return false; fs::permissions (home(), fs::perms::owner_all, e);
    const auto p = home() / a; { std::ofstream f (p, std::ios::binary | std::ios::trunc); if (! f) return false; }       // closed to everybody else before the key goes in
    fs::permissions (p, fs::perms::owner_read | fs::perms::owner_write, e); if (e) return false; std::ofstream f (p, std::ios::binary | std::ios::trunc); f << s; f.close(); return ! f.fail();
}

#if defined (__APPLE__)
struct Query
{
    explicit Query (const std::string& account)
    {
        d = CFDictionaryCreateMutable (nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks); CFStringRef a = CFStringCreateWithCString (nullptr, account.c_str(), kCFStringEncodingUTF8);
        CFDictionarySetValue (d, kSecClass, kSecClassGenericPassword); CFDictionarySetValue (d, kSecAttrService, CFSTR ("Solder AI key")); CFDictionarySetValue (d, kSecAttrAccount, a); CFRelease (a);
    }
    ~Query() { CFRelease (d); }
    CFMutableDictionaryRef d;
};
struct Secret { explicit Secret (const std::string& s) : data (CFDataCreate (nullptr, reinterpret_cast<const UInt8*> (s.data()), (CFIndex) s.size())) {} ~Secret() { CFRelease (data); } CFDataRef data; };
#elif defined (_WIN32)
std::wstring target (const std::string& a) { return L"Solder AI key/" + std::wstring (a.begin(), a.end()); }
#endif
}

#if defined (__APPLE__)
std::string load (const std::string& a)
{
    if (! folder().empty()) return loadFile (a);
    Query q (a); CFDictionarySetValue (q.d, kSecReturnData, kCFBooleanTrue); CFTypeRef r = nullptr; std::string s;
    if (SecItemCopyMatching (q.d, &r) == errSecSuccess && r != nullptr) { const auto d = static_cast<CFDataRef> (r); s.assign (reinterpret_cast<const char*> (CFDataGetBytePtr (d)), (size_t) CFDataGetLength (d)); CFRelease (r); } return s;
}
bool has (const std::string& a) { if (! folder().empty()) return ! loadFile (a).empty(); Query q (a); return SecItemCopyMatching (q.d, nullptr) == errSecSuccess; }
bool save (const std::string& a, const std::string& s)
{
    if (! folder().empty()) return saveFile (a, s);
    forget (a); Query q (a); Secret d (s); CFDictionarySetValue (q.d, kSecValueData, d.data); CFDictionarySetValue (q.d, kSecAttrLabel, CFSTR ("Solder AI key")); return SecItemAdd (q.d, nullptr) == errSecSuccess;
}
void forget (const std::string& a) { if (! folder().empty()) { std::error_code e; fs::remove (home() / a, e); return; } Query q (a); SecItemDelete (q.d); }

#elif defined (_WIN32)
std::string load (const std::string& a)
{
    if (! folder().empty()) return loadFile (a);
    PCREDENTIALW c = nullptr; std::string s; if (CredReadW (target (a).c_str(), CRED_TYPE_GENERIC, 0, &c) && c != nullptr) { s.assign (reinterpret_cast<const char*> (c->CredentialBlob), c->CredentialBlobSize); CredFree (c); } return s;
}
bool has (const std::string& a) { return ! load (a).empty(); }
bool save (const std::string& a, const std::string& s)
{
    if (! folder().empty()) return saveFile (a, s);
    auto t = target (a); std::wstring user = L"Solder"; CREDENTIALW c {}; c.Type = CRED_TYPE_GENERIC; c.TargetName = t.data(); c.UserName = user.data(); c.CredentialBlobSize = (DWORD) s.size(); c.CredentialBlob = reinterpret_cast<LPBYTE> (const_cast<char*> (s.data())); c.Persist = CRED_PERSIST_LOCAL_MACHINE; return CredWriteW (&c, 0) != FALSE;
}
void forget (const std::string& a) { if (! folder().empty()) { std::error_code e; fs::remove (home() / a, e); return; } CredDeleteW (target (a).c_str(), CRED_TYPE_GENERIC, 0); }

#else
std::string load (const std::string& a) { return loadFile (a); }
bool has (const std::string& a) { return ! loadFile (a).empty(); }
bool save (const std::string& a, const std::string& s) { return saveFile (a, s); }
void forget (const std::string& a) { std::error_code e; fs::remove (home() / a, e); }
#endif

} // namespace keys
