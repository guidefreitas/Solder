// Engineering-notation parsing: "100k", "4k7", "0.022u", "250pF", "1M", "2.2meg", "8 ohm"
#pragma once
#include <string>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <clocale>

namespace solder {

// Numbers in circuits always have a decimal point. The C library follows the program's language instead: a host set to
// Portuguese or German reads "4.7" as 4 and writes 4,7.
inline double readNumber (std::string t)
{
    const auto dot = t.find ('.'); const auto* l = std::localeconv();
    if (dot != std::string::npos && l != nullptr && l->decimal_point != nullptr && *l->decimal_point != 0) t.replace (dot, 1, l->decimal_point);
    return std::strtod (t.c_str(), nullptr);
}
inline std::string writeNumber (const char* format, int digits, double v)
{
    char b[64]; std::snprintf (b, sizeof b, format, digits, v); std::string r (b); const auto* l = std::localeconv();
    if (l != nullptr && l->decimal_point != nullptr) { const std::string p = l->decimal_point; const auto at = p.empty() || p == "." ? std::string::npos : r.find (p); if (at != std::string::npos) r.replace (at, p.size(), "."); }
    return r;
}

inline bool parseValue (const std::string& text, double& out)
{
    std::string s;
    for (size_t i = 0; i < text.size(); ++i)
    {
        const unsigned char c = (unsigned char) text[i];
        if (std::isspace (c)) continue;
        if (c == 0xC2 && i + 1 < text.size() && (unsigned char) text[i + 1] == 0xB5) { s += 'u'; ++i; continue; } // µ
        if (c == 0xCE && i + 1 < text.size() && (unsigned char) text[i + 1] == 0xBC) { s += 'u'; ++i; continue; } // μ
        if (c >= 0x80) continue;                       // ohm sign and friends
        s += c == ',' ? '.' : (char) c;
    }
    if (s.empty()) return false;

    size_t i = 0;
    std::string num;
    if (s[i] == '+' || s[i] == '-') num += s[i++];
    bool digits = false, dot = false;
    while (i < s.size() && (std::isdigit ((unsigned char) s[i]) || (s[i] == '.' && ! dot)))
    {
        if (s[i] == '.') dot = true; else digits = true;
        num += s[i++];
    }
    if (! digits) return false;
    if (i + 1 < s.size() && (s[i] == 'e' || s[i] == 'E')
        && (std::isdigit ((unsigned char) s[i + 1]) || s[i + 1] == '-' || s[i + 1] == '+'))
    {
        num += s[i++];
        num += s[i++];
        while (i < s.size() && std::isdigit ((unsigned char) s[i])) num += s[i++];
    }

    double mult = 1.0;
    if (i < s.size())
    {
        const std::string rest = s.substr (i);
        auto startsMeg = rest.size() >= 3 && std::tolower (rest[0]) == 'm' && std::tolower (rest[1]) == 'e' && std::tolower (rest[2]) == 'g';
        size_t used = 1;
        if (startsMeg) { mult = 1e6; used = 3; }
        else switch (rest[0])
        {
            case 'p': case 'P': mult = 1e-12; break;
            case 'n': case 'N': mult = 1e-9;  break;
            case 'u': case 'U': mult = 1e-6;  break;
            case 'm':           mult = 1e-3;  break;
            case 'k': case 'K': mult = 1e3;   break;
            case 'M':           mult = 1e6;   break;
            case 'G': case 'g': mult = 1e9;   break;
            case 'R': case 'r': mult = 1.0;   break;
            case 'F': case 'H': case 'V': case 'A': case 'W': case 'o': case 'O': case 'h': case 'v': case 'f': case '%':
                used = rest.size(); break;     // bare unit
            default: return false;
        }
        i += used;
        if (i < s.size() && std::isdigit ((unsigned char) s[i]) && ! dot)   // 4k7 style
        {
            num += '.';
            while (i < s.size() && std::isdigit ((unsigned char) s[i])) num += s[i++];
        }
    }
    out = readNumber (num) * mult;
    return std::isfinite (out);
}

inline std::string formatValue (double v, int sig = 3)
{
    if (v == 0) return "0";
    v = readNumber (writeNumber ("%.*e", sig - 1, v));      // rounded first, so 999.9 becomes 1k and not 1e+03
    static const struct { double m; const char* s; } tab[] = {
        {1e9,"G"},{1e6,"M"},{1e3,"k"},{1,""},{1e-3,"m"},{1e-6,"u"},{1e-9,"n"},{1e-12,"p"} };
    const double a = std::abs (v);
    for (auto& t : tab)
        if (a >= t.m * 0.9999999 || t.m == 1e-12)
            return writeNumber ("%.*g", sig, v / t.m) + t.s;
    return "0";
}

/** Where the wiper is on a pot made for equalizers, 0..1: nearly all of the resistance is around the middle, so that the boost or cut
    grows evenly. These are the 13 steps of Toshiba's TC9170 data sheet, in % of its 100k, with straight lines between them. */
inline double equalizerTaper (double x)
{
    static constexpr double steps[] = { 0, 0.7, 1.6, 3.2, 6.1, 13.8, 50, 86.2, 93.9, 96.8, 98.4, 99.3, 100 };
    const double at = (x < 0 ? 0 : (x > 1 ? 1 : x)) * 12; const int i = at >= 12 ? 11 : (int) at;
    return (steps[i] + (at - i) * (steps[i + 1] - steps[i])) / 100;
}

} // namespace solder
