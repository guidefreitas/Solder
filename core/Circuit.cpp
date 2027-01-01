#include "Circuit.h"
#include "Units.h"
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdint>
#if defined(_MSC_VER)
 #include <intrin.h>
#endif

#if defined(__GNUC__) || defined(__clang__)
 #define SOLDER_RESTRICT __restrict__
 #define SOLDER_INLINE inline __attribute__((always_inline))
#else
 #define SOLDER_RESTRICT __restrict
 #define SOLDER_INLINE __forceinline
#endif

namespace solder {

static constexpr double pi = 3.14159265358979323846;
static constexpr double Vt = 0.02585;

// ---------------------------------------------------------------------------------------------------
// Fast elementary functions (relative error < 1e-9), about 4x quicker than libm
static SOLDER_INLINE double fexp (double x) noexcept
{
    x = x < -700.0 ? -700.0 : (x > 700.0 ? 700.0 : x);
    const double t = x * 1.4426950408889634;
    const double k = std::floor (t + 0.5);
    const double r = (x - k * 0.693145751953125) - k * 1.42860682030941723212e-6;
    const double p = 1.0 + r * (1.0 + r * (0.5 + r * (1.0 / 6 + r * (1.0 / 24 + r * (1.0 / 120 + r * (1.0 / 720 + r * (1.0 / 5040 + r * (1.0 / 40320))))))));
    union { double d; int64_t i; } u;
    u.i = ((int64_t) k + 1023) << 52;
    return p * u.d;
}
static SOLDER_INLINE double flog (double x) noexcept   // x > 0, normal
{
    union { double d; int64_t i; } u;
    u.d = x;
    int64_t e = ((u.i >> 52) & 0x7ff) - 1023;
    u.i = (u.i & 0x000fffffffffffffLL) | 0x3ff0000000000000LL;
    double m = u.d;
    if (m > 1.4142135623730951) { m *= 0.5; ++e; }
    const double s = (m - 1.0) / (m + 1.0), s2 = s * s;
    return (double) e * 0.6931471805599453 + 2.0 * s * (1.0 + s2 * (1.0 / 3 + s2 * (1.0 / 5 + s2 * (1.0 / 7 + s2 * (1.0 / 9 + s2 * (1.0 / 11 + s2 * (1.0 / 13)))))));
}
// ln(1+e^x) and its derivative
static SOLDER_INLINE void softplus (double x, double& sp, double& sg) noexcept
{
    if (x > 36.0) { sp = x; sg = 1.0; return; }
    const double e = fexp (x);
    sg = e / (1.0 + e);
    sp = x < -18.0 ? e : flog (1.0 + e);
}

// ---------------------------------------------------------------------------------------------------
// y += Z[:, 0..cols) * x, column-major, rows a multiple of 8. This is where most of the memory traffic is.
template <int> static SOLDER_INLINE void gemvBody (double* SOLDER_RESTRICT y, const double* SOLDER_RESTRICT z, int rows, int cols, const double* SOLDER_RESTRICT x) noexcept
{
    int c = 0;
    for (; c + 4 <= cols; c += 4, z += 4 * rows)
    {
        const double a = x[c], b = x[c+1], d = x[c+2], e = x[c+3];
        const double *SOLDER_RESTRICT z0 = z, *SOLDER_RESTRICT z1 = z + rows, *SOLDER_RESTRICT z2 = z + 2 * rows, *SOLDER_RESTRICT z3 = z + 3 * rows;
        for (int r = 0; r < rows; ++r) y[r] += z0[r] * a + z1[r] * b + z2[r] * d + z3[r] * e;
    }
    for (; c < cols; ++c, z += rows) { const double a = x[c]; for (int r = 0; r < rows; ++r) y[r] += z[r] * a; }
}
static void gemvBase (double* y, const double* z, int rows, int cols, const double* x) noexcept { gemvBody<0> (y, z, rows, cols, x); }
#if (defined(__x86_64__) || defined(_M_X64)) && (defined(__GNUC__) || defined(__clang__))
#if defined(_MSC_VER)
// __builtin_cpu_supports needs Clang's runtime library, which isn't linked on Windows, so ask the processor itself
__attribute__((target ("xsave"))) static bool cpuHasAvx2() noexcept
{
    int r[4]; __cpuid (r, 0); if (r[0] < 7) return false;
    __cpuid (r, 1); const bool fma = (r[2] >> 12) & 1, osxsave = (r[2] >> 27) & 1, avx = (r[2] >> 28) & 1;
    if (! (fma && osxsave && avx) || (_xgetbv (0) & 6) != 6) return false;         // Windows must also save the wide registers
    __cpuidex (r, 7, 0); return (r[1] >> 5) & 1;
}
#else
static bool cpuHasAvx2() noexcept { __builtin_cpu_init(); return __builtin_cpu_supports ("avx2") && __builtin_cpu_supports ("fma"); }
#endif
__attribute__((target ("avx2,fma"))) static void gemvAvx2 (double* SOLDER_RESTRICT y, const double* SOLDER_RESTRICT z, int rows, int cols, const double* SOLDER_RESTRICT x) noexcept
{
    int c = 0;
    for (; c + 4 <= cols; c += 4, z += 4 * rows)
    {
        const double a = x[c], b = x[c+1], d = x[c+2], e = x[c+3];
        const double *z0 = z, *z1 = z + rows, *z2 = z + 2 * rows, *z3 = z + 3 * rows;
        for (int r = 0; r < rows; ++r) y[r] = __builtin_fma (z3[r], e, __builtin_fma (z2[r], d, __builtin_fma (z1[r], b, __builtin_fma (z0[r], a, y[r]))));
    }
    for (; c < cols; ++c, z += rows) { const double a = x[c]; for (int r = 0; r < rows; ++r) y[r] += z[r] * a; }
}
using GemvFn = void (*) (double*, const double*, int, int, const double*) noexcept;
static const bool hasAvx2 = cpuHasAvx2();
static const GemvFn gemv = hasAvx2 ? gemvAvx2 : gemvBase;
#else
static constexpr auto gemv = gemvBase;
#endif

// ---------------------------------------------------------------------------------------------------
// Solves A x = b for the Newton step. a is na x na, row-major, rows st apart (a multiple of 4, at least na). x replaces b.
// Four pivots are taken off a row at a time, so a row passes through memory once per four. Pivots are taken from the
// diagonal, which is nearly always safe here (A = I + D Z). Returns false where it isn't: a has then been overwritten.
template <int> static SOLDER_INLINE bool eliminateBody (double* SOLDER_RESTRICT a, double* SOLDER_RESTRICT b, int na, int st) noexcept
{
    constexpr double growth = 1e3;
    double inv[128];
    const int w = (na + 3) & ~3;
    for (int r = 0; r < na; ++r)
    {
        double* SOLDER_RESTRICT ar = a + r * st;
        const double size = std::max (1.0, std::abs (ar[r]));      // a conducting rectifier's whole row is huge, which is harmless
        double biggest = 0, br = b[r];
        int c = 0;
        for (; c + 4 <= r; c += 4)
        {
            const double *SOLDER_RESTRICT p0 = a + c * st, *SOLDER_RESTRICT p1 = p0 + st, *SOLDER_RESTRICT p2 = p1 + st, *SOLDER_RESTRICT p3 = p2 + st;
            const double f0 = ar[c] * inv[c];
            const double f1 = (ar[c+1] - f0 * p0[c+1]) * inv[c+1];
            const double f2 = (ar[c+2] - f0 * p0[c+2] - f1 * p1[c+2]) * inv[c+2];
            const double f3 = (ar[c+3] - f0 * p0[c+3] - f1 * p1[c+3] - f2 * p2[c+3]) * inv[c+3];
            biggest = std::max (biggest, std::max (std::max (std::abs (f0), std::abs (f1)), std::max (std::abs (f2), std::abs (f3))));
            br -= f0 * b[c] + f1 * b[c+1] + f2 * b[c+2] + f3 * b[c+3];
            for (int k = c + 4; k < w; k += 4)
                for (int j = k; j < k + 4; ++j) ar[j] = ar[j] - f0 * p0[j] - f1 * p1[j] - f2 * p2[j] - f3 * p3[j];
        }
        for (const int first = c; c < r; ++c)
        {
            const double* SOLDER_RESTRICT pc = a + c * st;
            const double f = ar[c] * inv[c];
            biggest = std::max (biggest, std::abs (f));
            br -= f * b[c];
            for (int k = first; k < w; k += 4)
                for (int j = k; j < k + 4; ++j) ar[j] -= f * pc[j];
        }
        b[r] = br;
        if (! (biggest < growth * size) || ! (std::abs (ar[r]) > 1e-9)) return false;
        inv[r] = 1.0 / ar[r];
    }
    for (int r = na - 1; r >= 0; --r)
    {
        double t = b[r];
        const double* ar = a + r * st;
        for (int k = r + 1; k < na; ++k) t -= ar[k] * b[k];
        b[r] = t * inv[r];
    }
    return true;
}

// The triode equations of evalDevice, four tubes at a time. It must stay in step with them.
#if defined(__GNUC__) || defined(__clang__)
 #define SOLDER_BATCH_TRIODES 1
typedef double V4 __attribute__((vector_size (32)));
typedef int64_t I4 __attribute__((vector_size (32)));
static SOLDER_INLINE void vexp (const V4& in, V4& out) noexcept
{
    V4 x = in < -700.0 ? V4{} - 700.0 : in; x = x > 700.0 ? V4{} + 700.0 : x;
    const V4 magic = V4{} + 6755399441055744.0;             // adding 1.5 * 2^52 rounds to an integer, held in the low bits
    const V4 q = x * 1.4426950408889634 + magic, k = q - magic;
    const V4 r = (x - k * 0.693145751953125) - k * 1.42860682030941723212e-6;
    const V4 p = 1.0 + r * (1.0 + r * (0.5 + r * (1.0 / 6 + r * (1.0 / 24 + r * (1.0 / 120 + r * (1.0 / 720 + r * (1.0 / 5040 + r * (1.0 / 40320))))))));
    out = p * (V4) (((I4) q + 1023) << 52);
}
static SOLDER_INLINE void vlog (const V4& x, V4& out) noexcept
{
    const I4 bits = (I4) x, magicBits = I4{} + 0x4330000000000000LL;
    V4 e = (V4) (((bits >> 52) & 0x7ff) | magicBits) - (4503599627370496.0 + 1023.0);
    V4 m = (V4) ((bits & 0x000fffffffffffffLL) | 0x3ff0000000000000LL);
    const I4 big = m > 1.4142135623730951;
    m = big ? m * 0.5 : m; e = big ? e + 1.0 : e;
    const V4 s = (m - 1.0) / (m + 1.0), s2 = s * s;
    out = e * 0.6931471805599453 + 2.0 * s * (1.0 + s2 * (1.0 / 3 + s2 * (1.0 / 5 + s2 * (1.0 / 7 + s2 * (1.0 / 9 + s2 * (1.0 / 11 + s2 * (1.0 / 13)))))));
}
static SOLDER_INLINE void vsoftplus (const V4& x, V4& sp, V4& sg) noexcept
{
    V4 e, l;
    vexp (x, e);
    vlog (1.0 + e, l);
    sg = e / (1.0 + e);
    sp = x > 36.0 ? x : (x < -18.0 ? e : l);
}
static SOLDER_INLINE bool any (const I4& m) noexcept { return (m[0] | m[1] | m[2] | m[3]) != 0; }
#endif

template <int> static SOLDER_INLINE void triodesBody (const double* k, const int* port, const double* v, double* cur, double* D) noexcept
{
#if SOLDER_BATCH_TRIODES
    V4 K[10], vg, vp, sp, sg, l, ig {}, dg {};
    std::memcpy (K, k, sizeof (K));
    for (int j = 0; j < 4; ++j) { vg[j] = v[port[j]] + k[36 + j]; vp[j] = v[port[j] + 1]; }
    vsoftplus (K[7] * vg, sp, sg);
    const I4 grid = sp >= 1e-9;
    if (any (grid))
    {
        const V4 q = (grid ? sp : V4{} + 1.0) / K[7];
        vlog (q, l); vexp (K[8] * l, l);
        ig = grid ? K[6] * l : V4{};
        dg = grid ? K[6] * l * K[8] * sg / q : V4{};
    }
    // sqrt written out so that every compiler uses the vector instruction
    const V4 q2 = K[4] + vp * vp;
    V4 q; for (int j = 0; j < 4; ++j) q[j] = std::sqrt (q2[j]);
    const V4 iq = 1.0 / q, ve = vg + K[5];
    vsoftplus (K[3] * (K[0] + ve * iq), sp, sg);
    const V4 E = vp * sp / K[3];
    const I4 on = E >= 1e-12;                               // false for a plate at or below the cathode too
    const V4 Es = on ? E : V4{} + 1.0;
    vlog (Es, l); vexp (K[1] * l, l);
    const V4 ip = on ? K[2] * l : V4{}, s = K[1] * ip / Es;
    const V4 i1 = ip + vp * 1e-9, d3 = s * vp * sg * iq, d4 = s * (sp / K[3] - vp * vp * ve * sg * iq * iq * iq) + 1e-9;
    for (int j = 0; j < 4; ++j)
    {
        double* i = cur + port[j]; double* d = D + port[j] * 3;
        i[0] = ig[j]; i[1] = i1[j]; d[0] = dg[j]; d[1] = 0; d[3] = d3[j]; d[4] = d4[j];
    }
#else
    (void) k; (void) port; (void) v; (void) cur; (void) D;
#endif
}

#if (defined(__x86_64__) || defined(_M_X64)) && (defined(__GNUC__) || defined(__clang__))
#define SOLDER_AVX2 __attribute__((target ("avx2,fma")))
SOLDER_AVX2 static bool eliminateAvx2 (double* a, double* b, int na, int st) noexcept { return eliminateBody<1> (a, b, na, st); }
SOLDER_AVX2 static void triodesAvx2 (const double* k, const int* port, const double* v, double* cur, double* D) noexcept { triodesBody<1> (k, port, v, cur, D); }
static bool eliminateBase (double* a, double* b, int na, int st) noexcept { return eliminateBody<0> (a, b, na, st); }
static void triodesBase (const double* k, const int* port, const double* v, double* cur, double* D) noexcept { triodesBody<0> (k, port, v, cur, D); }
static const auto eliminate = hasAvx2 ? eliminateAvx2 : eliminateBase;
static const auto evalTriodes = hasAvx2 ? triodesAvx2 : triodesBase;
#else
static bool eliminate (double* a, double* b, int na, int st) noexcept { return eliminateBody<0> (a, b, na, st); }
static void evalTriodes (const double* k, const int* port, const double* v, double* cur, double* D) noexcept { triodesBody<0> (k, port, v, cur, D); }
#endif

// ---------------------------------------------------------------------------------------------------
std::unique_ptr<Circuit> Circuit::build (const Schematic& sch, std::vector<Diagnostic>& diag)
{
    std::unique_ptr<Circuit> cp (new Circuit());
    Circuit& c = *cp;
    c.nets = sch.extractNets();
    c.nNodes = c.nTotal = (int) c.nets.netNames.size();
    bool ok = true, haveIn = false, haveOut = false;

    auto error = [&] (const Part& p, const std::string& m) { diag.push_back ({ true, p.name, m }); ok = false; };
    auto warn  = [&] (const Part& p, const std::string& m) { diag.push_back ({ false, p.name, m }); };

    std::vector<int> pinCount (c.nets.netNames.size(), 0);
    {   // names must be unique: state is carried over by name
        std::map<std::string, int> seen;
        for (auto& p : sch.parts) if (p.type != PartType::Ground && p.type != PartType::Label && ++seen[p.name] == 2) error (p, "Two parts are called " + p.name + ". Rename one of them.");
        for (size_t i = 0; i < sch.parts.size(); ++i) if (sch.parts[i].type != PartType::Label) for (int n : c.nets.pinNet[i]) ++pinCount[(size_t) n];
        for (size_t i = 0; i < sch.parts.size(); ++i)
        {
            auto& p = sch.parts[i];
            if (p.type == PartType::Label || p.type == PartType::Ground) continue;
            auto& pins = partDef (p.type).pins;
            for (size_t k = 0; k < pins.size(); ++k)
                if (c.nets.pinNet[i][k] != 0 && pinCount[(size_t) c.nets.pinNet[i][k]] < 2 && p.type != PartType::Pot && p.type != PartType::Rotary && ! (p.type == PartType::Tape && k > 3))        // an echo needn't use all its heads
                    warn (p, std::string ("Pin ") + pins[k].name + " isn't connected to anything.");
        }
    }

    // Tubes wired in parallel (output tubes, mostly) with identical models and identical grid, screen and plate resistors sit at
    // identical voltages, always. Solve each such group once with the current of the whole group.
    std::vector<int> twinOf (sch.parts.size(), -1), group (sch.parts.size(), 1);
    {
        auto feed = [&] (int net, size_t tube) -> int      // the one resistor that shares a private net with this tube
        {
            if (net == 0 || pinCount[(size_t) net] != 2) return -1;
            for (size_t i = 0; i < sch.parts.size(); ++i) if (i != tube && sch.parts[i].type == PartType::Resistor && (c.nets.pinNet[i][0] == net || c.nets.pinNet[i][1] == net)) return (int) i;
            return -1;
        };
        auto same = [&] (size_t a, size_t b, size_t pin)
        {
            const int na = c.nets.pinNet[a][pin], nb = c.nets.pinNet[b][pin];
            if (na == nb) return true;
            const int ra = feed (na, a), rb = feed (nb, b);
            if (ra < 0 || rb < 0 || ra == rb || sch.parts[(size_t) ra].get ("value") != sch.parts[(size_t) rb].get ("value")) return false;
            auto far = [&] (int res, int net) { auto& q = c.nets.pinNet[(size_t) res]; return q[0] == net ? q[1] : q[0]; };
            return far (ra, na) == far (rb, nb);
        };
        for (size_t b = 0; b < sch.parts.size(); ++b)
        {
            const auto t = sch.parts[b].type;
            if (t != PartType::Pentode && t != PartType::Triode) continue;
            for (size_t a = 0; a < b; ++a)
            {
                if (sch.parts[a].type != t || twinOf[a] >= 0 || sch.parts[a].params != sch.parts[b].params) continue;
                auto &na = c.nets.pinNet[a], &nb = c.nets.pinNet[b];
                if ((t == PartType::Pentode ? ! same (a, b, 0) : na[0] != nb[0]) || na[2] != nb[2] || ! same (a, b, 1) || (t == PartType::Pentode && ! same (a, b, 3))) continue;
                twinOf[b] = (int) a; ++group[a];
                break;
            }
        }
    }

    auto G  = [&] (int a, int b, double g) { if (a != b) c.conds.push_back ({ a, b, g }); };
    auto R  = [&] (int a, int b, double r) { G (a, b, 1.0 / std::max (r, 1e-3)); };
    auto C  = [&] (int a, int b, double v, const std::string& key) { if (a != b && v > 0) c.states.push_back ({ a, b, false, v, key }); };
    auto L  = [&] (int a, int b, double v, const std::string& key) { if (a != b) c.states.push_back ({ a, b, true, std::max (v, 1e-9), key }); };
    auto vsrc = [&] (int a, int b, double rs, Src kind, double amp, double f, int idx, const std::string& part)
    {
        rs = std::max (rs, 1e-3);
        R (a, b, rs);
        c.sources.push_back ({ a, b, kind, amp / rs, f, idx, part }); if (kind == Src::AC && (f == 50 || f == 60)) c.sources.back().drawnHz = f;
    };
    // Transformers with a primary: the mains behind the primary's resistance, which all their windings share
    std::map<std::string, int> primaries; constexpr double line = 120;
    for (auto& p : sch.parts) if (p.type == PartType::PowerTransformer || p.type == PartType::VAC)
    {
        double rp = 0, f = 60; if (! parseValue (p.get ("rp"), rp) || rp <= 0 || rp > 1e5 || ! parseValue (p.get ("freq"), f) || (p.type == PartType::VAC && ! p.get ("on").empty())) continue;
        const int m = primaries[p.name] = c.node(); vsrc (m, 0, rp, Src::AC, line * std::sqrt (2.0), f, 0, p.name);
    }
    auto port = [&] (int a, int b) { c.ports.push_back ({ a, b }); return (int) c.ports.size() - 1; };

    for (size_t idx = 0; idx < sch.parts.size() && c.ports.size() < 200; ++idx)
    {
        const Part& p = sch.parts[idx];
        const auto& nt = c.nets.pinNet[idx];
        bool bad = false;
        auto val = [&] (const char* key, double lo, double hi) -> double
        {
            double x = 0;
            const auto s = p.get (key);
            const char* label = key;
            for (auto& pd : partDef (p.type).params) if (std::strcmp (pd.key, key) == 0) label = pd.label;
            if (! parseValue (s, x)) { error (p, std::string (label) + ": can't read \"" + s + "\". Try something like 100k, 4k7 or 0.022u."); bad = true; return lo; }
            if (x < lo || x > hi) { error (p, std::string (label) + " " + s + " is out of range (" + formatValue (lo) + " to " + formatValue (hi) + ")."); bad = true; return std::min (hi, std::max (lo, x)); }
            return x;
        };
        auto model = [&] (ModelKind k, DeviceModel& m)
        {
            auto* f = findModel (p.get ("model"), k);
            if (f == nullptr) { error (p, "Unknown model \"" + p.get ("model") + "\"."); bad = true; return; }
            m = *f;
            std::string e;
            if (! applyTweaks (m, p.get ("tweak"), e)) { error (p, e); bad = true; }
        };
        auto addTransformer = [&] (int pa, int ct, int pb, int s1, int s2, int tapA = -1, int tapB = -1)
        {
            const double zp = val ("zp", 1, 1e6), zs = val ("zs", 0.1, 1e6), lp = val ("lp", 1e-3, 1e4), ll = val ("ll", 0, 10), rp = val ("rp", 0, 1e5), rs = val ("rs", 0, 1e5), cw = val ("cp", 0, 1e-6), w = val ("watts", 1e-3, 1e4), fsat = val ("fsat", 1, 1e4);
            const double tap = tapA >= 0 ? val ("tap", 1, 99) / 100 : 0;
            if (bad) return;
            const int core = c.node();
            const bool pp = ct >= 0;
            auto half = [&] (int a, int b, double n, double r, double leak, const char* key)
            {
                int x = a;
                if (leak > 0) { x = c.node(); L (a, x, leak, p.name + key); R (a, x, 2 * pi * 40000.0 * leak); }   // leakage with winding losses
                c.windings.push_back ({ x, b, core, n, std::max (r, 1e-3) });
            };
            if (tapA >= 0)      // each half of the primary in two parts, with the screen tap between them
            {
                const double outer = 0.5 * (1 - tap), inner = 0.5 * tap;
                half (pa, tapA, outer, rp * outer, ll / 2, ".l1"); half (tapA, ct, inner, rp * inner, 0, ""); half (ct, tapB, inner, rp * inner, 0, "");
                int x = pb; if (ll > 0) { x = c.node(); L (pb, x, ll / 2, p.name + ".l2"); R (pb, x, 2 * pi * 40000.0 * ll / 2); } half (tapB, x, outer, rp * outer, 0, "");
            }
            else if (pp) { half (pa, ct, 0.5, rp / 2, ll / 2, ".l1"); half (ct, pb, 0.5, rp / 2, 0, ".l2x"); if (ll > 0) { auto& last = c.windings.back(); const int x = c.node(); L (pb, x, ll / 2, p.name + ".l2"); R (pb, x, 2 * pi * 40000.0 * ll / 2); last.b = x; } }
            else half (pa, pb, 1.0, rp, ll, ".l1");
            // Push-pull: the secondary's hot end is in phase with P2 (polarity dots on the symbol)
            c.windings.push_back ({ pp ? s2 : s1, pp ? s1 : s2, core, std::sqrt (zs / zp), std::max (rs, 1e-3) });
            L (core, 0, lp, p.name + ".lm");
            const int lmState = (int) c.states.size() - 1;
            C (pa, pb, cw, p.name + ".cw");
            const double lamSat = std::sqrt (2 * w * zp) / (2 * pi * fsat);
            Device d (Dev::Core, port (core, 0));
            d.part = p.name; d.k[0] = lamSat; d.k[1] = 5.0 * lamSat / lp; d.k[2] = lmState; d.k[3] = lp;
            c.devices.push_back (d);
        };

        if (twinOf[idx] >= 0)
        {
            const auto& na = c.nets.pinNet[(size_t) twinOf[idx]];
            G (nt[1], na[1], 1e3); if (p.type == PartType::Pentode) { G (nt[3], na[3], 1e3); G (nt[0], na[0], 1e3); }
            for (auto& d : c.devices) if (d.part == sch.parts[(size_t) twinOf[idx]].name) d.twins.push_back (p.name);
            continue;
        }

        switch (p.type)
        {
            case PartType::Resistor:  { double r = val ("value", 0, 1e12); if (p.params.count ("passed")) r = 1; if (! bad) R (nt[0], nt[1], r); break; }
            case PartType::Capacitor: { const double v = val ("value", 0, 1), esr = val ("esr", 0, 1e6), leak = val ("leak", 0, 1e13); if (bad) break; if (leak > 0) R (nt[0], nt[1], leak); int a = nt[0]; if (esr > 0) { a = c.node(); R (nt[0], a, esr); } C (a, nt[1], v, p.name); break; }
            case PartType::Inductor:  { double v = val ("value", 1e-9, 1e4); if (p.params.count ("passed")) v = 1e-6; const double r = val ("r", 0, 1e6); if (bad) break; const int a = c.node(); R (nt[0], a, std::max (r, 0.01)); L (a, nt[1], v, p.name); break; }
            case PartType::Pot:
            {
                const double r = val ("value", 1, 1e9), mid = val ("mid", 0.5, 99.5) / 100, set = val ("set", 0, 10) / 10, order = val ("order", -1000, 1000);
                if (bad) break;
                const auto tp = p.get ("taper");
                const int taper = tp == "linear" ? 0 : (tp == "audio" ? 1 : (tp == "equalizer" ? 3 : 2));
                c.controlInfos.push_back ({ p.name, p.get ("knob"), set, order, false });
                const int ctl = (int) c.controlInfos.size() - 1;
                if (p.params.count ("passed")) { R (nt[0], nt[1], 1); break; }
                c.vars.push_back ({ nt[0], nt[1], ctl, 0, r, mid, taper });   // clockwise end to wiper
                c.vars.push_back ({ nt[1], nt[2], ctl, 1, r, mid, taper });
                break;
            }
            case PartType::Switch:
            {
                const double order = val ("order", -1000, 1000);
                if (bad) break;
                const bool invert = p.get ("on") == "open"; const SwitchSetting sw (p);
                c.controlInfos.push_back ({ p.name, p.get ("knob"), sw.value, order, true, sw.steps });
                VarR vr { nt[0], nt[1], (int) c.controlInfos.size() - 1, 2, 0.05, 0.5, 0 }; vr.invert = invert; vr.threshold = sw.threshold; if (sw.at != 0) { vr.role = 5; vr.contact = (int) sw.at; vr.last = sw.steps - 1; }
                c.vars.push_back (vr);
                break;
            }
            case PartType::Rotary:
            {
                const double order = val ("order", -1000, 1000), n = std::round (val ("positions", 2, 6)), set = std::round (val ("set", 1, 6));
                if (bad) break;
                c.controlInfos.push_back ({ p.name, p.get ("knob"), std::min (1.0, (set - 1) / (n - 1)), order, false, (int) n });
                for (int k = 0; k < (int) n; ++k)
                {
                    VarR vr { nt[k], nt[6], (int) c.controlInfos.size() - 1, 3, 0.05, 0.5, 0 }; vr.contact = k; vr.last = (int) n - 1;
                    c.vars.push_back (vr);
                }
                break;
            }
            case PartType::VDC: { const double v = val ("value", -5000, 5000), rs = val ("rs", 0, 1e9); if (! bad) { vsrc (nt[0], nt[1], rs, Src::DC, v, 0, 0, p.name); c.sources.back().follows = p.get ("mains") == "follows"; } break; }
            case PartType::VAC: { const double v = val ("value", 0, 5000), f = val ("freq", 0.01, 20000), rs = val ("rs", 0, 1e9); val ("rp", 0, 1e5); if (bad) break;
                const auto on = p.get ("on"); const auto it = primaries.find (on.empty() ? p.name : on);
                if (it != primaries.end()) { c.windings.push_back ({ nt[0], nt[1], it->second, v / line, std::max (rs, 1e-3) }); break; }
                if (! on.empty()) warn (p, "There is no supply called " + on + " with a primary resistance, so this winding is simulated on its own.");
                vsrc (nt[0], nt[1], rs, Src::AC, v * std::sqrt (2.0), f, 0, p.name); break; }
            case PartType::PowerTransformer:
            {
                const double v = val ("value", 1, 5000), rs = val ("rs", 0, 1e5), f = val ("freq", 10, 1000); val ("rp", 0, 1e5);
                if (bad) break;
                if (const auto it = primaries.find (p.name); it != primaries.end()) { for (int k = 0; k < 2; ++k) c.windings.push_back ({ nt[k], nt[k + 1], it->second, v / line, std::max (rs, 1e-3) }); break; }
                vsrc (nt[0], nt[1], rs, Src::AC,  v * std::sqrt (2.0), f, 0, p.name);
                vsrc (nt[2], nt[1], rs, Src::AC, -v * std::sqrt (2.0), f, 0, p.name);
                break;
            }
            case PartType::Input:
                if (haveIn) { error (p, "There can only be one guitar input."); break; }
                haveIn = true; { const double rs = val ("rs", 0, 1e9); if (bad) break; vsrc (nt[0], 0, std::max (rs, 0.1), Src::In, 1.0, 0, 0, p.name);
                    if (sch.guitar) { c.guitarSource = (int) c.sources.size() - 1; c.guitarNode = nt[0]; c.inputOhms = std::max (rs, 0.1); c.vars.push_back ({ nt[0], 0, -1, 4, 1, 0.5, 0 }); } } break;
            case PartType::Output:
                if (p.get ("side") == "right") { if (c.outRight >= 0) error (p, "There can only be one output probe for the right speaker."); c.outRight = nt[0]; val ("fs", 1e-6, 1e5); break; }
                if (haveOut) { error (p, "There can only be one main output probe. For an amp with two power amps, set the second one to the right speaker."); break; }
                haveOut = true; c.outNode = nt[0]; c.outGain = std::pow (10.0, val ("level", -60, 60) / 20); c.fullScale = val ("fs", 1e-6, 1e5) / c.outGain; break;
            case PartType::Triode:
            {
                DeviceModel m; model (ModelKind::Triode, m); const double par = val ("par", 0.1, 16) * group[idx];
                if (bad) break;
                const int P = nt[0], Gr = nt[1], Kc = nt[2]; const bool remote = m.get ("remote") > 0;
                Device d (remote ? Dev::Remote : Dev::Triode, port (Gr, Kc)); port (P, Kc);
                d.part = p.name; d.pmax = m.get ("pmax", 1) * par / group[idx];
                if (remote)
                {
                    const double kk[] = { m.get ("k") * par / m.get ("kg1"), m.get ("ep"), m.get ("g0"), m.get ("g1"), m.get ("eg"), 0, m.get ("gg") * par, m.get ("cg"), m.get ("xi"), 0, m.get ("s0"), m.get ("s1"), m.get ("s2") };
                    std::copy (std::begin (kk), std::end (kk), d.k); c.devices.push_back (d); C (Gr, Kc, m.get ("cgk") * par, p.name + ".cgk"); C (Gr, P, m.get ("cgp") * par, p.name + ".cgp"); break;
                }
                const double kk[] = { 1 / m.get ("mu"), m.get ("ex"), 2 * par / m.get ("kg1"), m.get ("kp"), m.get ("kvb"), m.get ("vct"), m.get ("gg") * par, m.get ("cg"), m.get ("xi") };
                std::copy (std::begin (kk), std::end (kk), d.k);
                c.devices.push_back (d);
                C (Gr, Kc, m.get ("cgk") * par, p.name + ".cgk"); C (Gr, P, m.get ("cgp") * par, p.name + ".cgp");
                break;
            }
            case PartType::Pentode:
            {
                DeviceModel m; model (ModelKind::Pentode, m); const double par = val ("par", 0.1, 16) * group[idx];
                if (bad) break;
                const int P = nt[0], Gr = nt[1], Kc = nt[2], S = nt[3];
                Device d (Dev::Pentode, port (Gr, Kc)); port (P, Kc); port (S, Kc);
                d.part = p.name; d.pmax = m.get ("pmax", 12) * par / group[idx];
                const double kk[] = { 1 / m.get ("mu"), m.get ("ex"), 2 * par / m.get ("kg1"), m.get ("kp"), 1 / m.get ("kvb"), m.get ("lam"), 2 * par / m.get ("kg2"), m.get ("ks"), m.get ("gg") * par, m.get ("cg"), m.get ("xi") };
                std::copy (std::begin (kk), std::end (kk), d.k);
                c.devices.push_back (d);
                C (Gr, Kc, m.get ("cgk") * par, p.name + ".cgk"); C (Gr, P, m.get ("cgp") * par, p.name + ".cgp");
                break;
            }
            case PartType::Rectifier:
            {
                DeviceModel m; model (ModelKind::Rectifier, m); if (bad) break;
                for (int k = 0; k < 2; ++k) { Device d (Dev::VacDiode, port (nt[(size_t) k], nt[2])); d.part = p.name; d.k[0] = m.get ("perv"); c.devices.push_back (d); }
                break;
            }
            case PartType::Diode:
            {
                DeviceModel m; model (ModelKind::Diode, m); if (bad) break;
                Device d (Dev::Diode, port (nt[0], nt[1])); d.part = p.name; d.k[0] = m.get ("is"); d.k[1] = 1 / (m.get ("n") * Vt); d.k[5] = 20; d.k[4] = std::log (d.k[5] / d.k[0]) / d.k[1];
                c.devices.push_back (d);
                if (const double bv = m.get ("bv"); bv > 0)
                {
                    // Breakdown: a second junction the other way round, behind a battery that puts 5 mA at the zener voltage
                    const double nv = m.get ("nbv") * Vt, knee = nv * std::log (5e-3 / 1e-14);
                    const int x = c.node(); vsrc (x, nt[0], 0.1, Src::DC, bv - knee, 0, 0, p.name + ".bv");
                    Device z (Dev::Diode, port (nt[1], x)); z.part = p.name; z.k[0] = 1e-14; z.k[1] = 1 / nv; z.k[5] = 20; z.k[4] = std::log (z.k[5] / z.k[0]) / z.k[1];
                    c.devices.push_back (z);
                }
                C (nt[0], nt[1], m.get ("cj"), p.name + ".cj");
                G (nt[0], nt[1], 1e-8);         // reverse leakage; also keeps a winding behind a bridge from floating
                break;
            }
            case PartType::BJT:
            {
                DeviceModel m; model (ModelKind::BJT, m); if (bad) break;
                const bool pnp = m.get ("pnp") > 0.5;
                const int Cc = nt[0], B = nt[1], E = nt[2];
                Device d (Dev::BJT, pnp ? port (E, B) : port (B, E)); pnp ? port (Cc, B) : port (B, Cc);
                d.part = p.name; d.k[0] = m.get ("is"); d.k[1] = 1 / (m.get ("n") * Vt); d.k[2] = 1 + 1 / m.get ("bf"); d.k[3] = 1 + 1 / m.get ("br"); d.k[5] = 2; d.k[4] = std::log (d.k[5] / d.k[0]) / d.k[1];
                c.devices.push_back (d);
                break;
            }
            case PartType::JFET:
            {
                DeviceModel m; model (ModelKind::JFET, m); if (bad) break;
                Device d (Dev::JFET, port (nt[1], nt[2])); port (nt[0], nt[2]);
                d.part = p.name; d.k[0] = m.get ("beta"); d.k[1] = m.get ("vto"); d.k[2] = m.get ("lambda");
                c.devices.push_back (d);
                break;
            }
            case PartType::OpAmp:
            {
                DeviceModel m; model (ModelKind::OpAmp, m); if (bad) break;
                const double vcc = val ("vcc", -100, 100), vee = val ("vee", -100, 100), swing = (vcc - vee) / 2 - m.get ("drop"), rout = std::max (0.1, m.get ("rout")), sag = val ("sag", 0, 1e4), cap = val ("cap", 1e-6, 1);
                if (bad) break;
                if (swing < 0.1) { error (p, "The rails are too close together: the output has no room to move."); break; }
                if (p.get ("limits") == "never reached")
                {
                    R (nt[2], 0, rout); c.gains.push_back ({ nt[2], nt[0], nt[1], m.get ("gain") / rout });
                    if (vcc + vee != 0) c.sources.push_back ({ nt[2], 0, Src::DC, (vcc + vee) / 2 / rout, 0, 0, p.name });
                    break;
                }
                c.hasOpAmp = true; Device d (Dev::OpAmp, port (nt[0], nt[1])); port (nt[2], 0);
                d.part = p.name; d.k[0] = 2 * pi * m.get ("gbw") / m.get ("slew"); d.k[1] = m.get ("slew"); d.k[2] = 2 * pi * m.get ("gbw") / m.get ("gain"); d.k[3] = (vcc + vee) / 2; d.k[4] = swing; d.k[5] = 1 / rout;
                d.k[6] = sag; d.k[7] = cap; d.k[8] = vcc; d.k[9] = vee; d.k[10] = m.get ("drop"); d.follows = p.get ("mains") == "follows"; d.rail[0] = vcc; d.rail[1] = vee;
                R (nt[2], 0, rout);
                c.devices.push_back (d);
                break;
            }
            case PartType::VCA:
            {
                const double gain = val ("gain", 0, 100), full = val ("full", -100, 100), zero = val ("zero", -100, 100), rin = val ("rin", 0.1, 1e6), vcc = val ("vcc", -100, 100), vee = val ("vee", -100, 100), drop = val ("drop", 0, 50);
                if (bad) break;
                if (std::abs (full - zero) < 1e-2) { error (p, "The control voltages for full gain and for no gain have to be different."); break; }
                if (vcc - vee - 2 * drop < 0.2) { error (p, "The rails are too close together: the output has no room to move."); break; }
                Device d (Dev::VCA, port (nt[0], nt[3])); port (nt[1], nt[3]); port (nt[2], 0);
                d.part = p.name; d.k[0] = gain / rin; d.k[1] = zero; d.k[2] = 1 / (full - zero); d.k[3] = vcc - drop; d.k[4] = vee + drop;
                R (nt[0], nt[3], rin); R (nt[1], nt[3], 1e7); R (nt[2], nt[3], 1e7);
                c.devices.push_back (d);
                break;
            }
            case PartType::OutputTransformer: addTransformer (nt[0], nt[1], nt[2], nt[3], nt[4]); break;
            case PartType::UltralinearTransformer: addTransformer (nt[0], nt[2], nt[4], nt[5], nt[6], nt[1], nt[3]); break;
            case PartType::Transformer:       addTransformer (nt[0], -1, nt[1], nt[2], nt[3]); break;
            case PartType::Speaker:
            {
                const double re = val ("re", 0.1, 1000), le = val ("le", 1e-7, 1), fs = val ("fs", 5, 5000), qms = val ("qms", 0.05, 100), qes = val ("qes", 0.05, 100);
                if (bad) break;
                const int a = c.node(), b = c.node();
                R (nt[0], a, re);
                const double count = val ("count", 1, 64), mms = val ("mms", 0.1, 1000) * 1e-3, travel = val ("travel", 0, 100) * 1e-3, air = val ("air", 0, 10000) * 0.01, vent = val ("vent", 0, 10000) * 0.01, ventq = val ("ventq", 0.1, 100), watts = val ("watts", 0, 1e4), rough = val ("rough", 0, 1000) * 0.01, bends = val ("bends", 10, 1000) * 0.01; if (bad) break;
                const double w = 2 * pi * fs; const bool lossy = p.get ("coil") == "lossy" || travel > 0 || watts > 0 || rough > 0; const LossyCoil q (le);
                if (! lossy) { L (a, b, le, p.name + ".le"); R (a, b, 2 * pi * 6000 * le); }        // eddy losses flatten the inductive rise
                else
                {
                    const int m = c.node(), n = c.node();
                    L (a, m, q.l0, p.name + ".le"); L (m, n, q.l1, p.name + ".le1"); R (m, n, q.r1); L (n, b, q.l2, p.name + ".le2"); R (n, b, q.r2);
                }
                if (travel > 0 || watts > 0 || rough > 0)
                {
                    Cone k; k.part = p.name; k.coil = q; k.re = re; k.ls = re / (w * qes); k.bl = std::sqrt (w * mms * re / qes) * std::sqrt (count); k.travel = travel;
                    k.breakup.push = rough * k.bl / (count * mms * Breakup::reference); k.breakup.pitch = bends; k.kelvinPerWatt = watts > 0 ? 120 / (watts * count) : 0; k.coilState = (int) c.states.size() - 3; k.plus = nt[0]; k.minus = nt[1];
                    const int i = (int) c.cones.size(); c.sources.push_back ({ nt[0], a, Src::Cone, 1 / re, 0, 2 * i, p.name }); c.sources.push_back ({ b, nt[1], Src::Cone, -1.0, 0, 2 * i + 1, p.name });
                    k.springState = k.coilState + 3; c.cones.push_back (k);
                }
                const double ls = re / (w * qes), cs = qes / (w * re);
                R (b, nt[1], re * qms / qes); L (b, nt[1], ls, p.name + ".ls"); C (b, nt[1], cs, p.name + ".cs");
                if (air > 1e-4)               // the box: a spring, resting on the mass of air that moves through an open back
                {
                    if (vent < 1e-4) L (b, nt[1], ls / air, p.name + ".lb");
                    else { const int m = c.node(); const double lb = ls / air, cb = cs * vent; L (b, m, lb, p.name + ".lb"); C (m, nt[1], cb, p.name + ".cb"); R (m, nt[1], ventq * std::sqrt (lb / cb)); }
                }
                break;
            }
            case PartType::SpringTank:
            {
                const double zin = val ("zin", 0.5, 1e5), zout = val ("zout", 1, 1e6), decay = val ("decay", 0.1, 20), gain = val ("gain", 0, 1000);
                if (bad) break;
                const int a = c.node(), b = c.node();
                Spring s { nt[0], a, zin * 0.12, decay, gain, {}, 0 };
                R (nt[0], a, s.senseR); L (a, nt[1], zin * 0.99 / (2 * pi * 1000), p.name + ".li");
                vsrc (b, nt[3], zout * 0.09, Src::Spring, 1.0, 0, (int) c.springs.size(), p.name);
                L (b, nt[2], zout * 0.995 / (2 * pi * 1000), p.name + ".lo");
                c.springs.push_back (std::move (s));
                break;
            }
            case PartType::BucketBrigade:
            {
                BucketClock k; k.v1 = val ("v1", -1000, 1000); k.d1 = val ("d1", 1e-5, 1); k.v2 = val ("v2", -1000, 1000); k.d2 = val ("d2", 1e-5, 1); k.shortest = val ("dmin", 2e-4, 1); k.longest = val ("dmax", 2e-4, 1); const double bias = val ("bias", -1000, 1000), lim = val ("limit", 1e-3, 1000), ro = val ("rout", 1, 1e6);
                if (bad) break;
                if (std::abs (k.v1 - k.v2) < 1e-3) { error (p, "The two clock voltages have to be different."); break; }
                if (k.shortest >= k.longest) { error (p, "The longest delay has to be longer than the shortest."); break; }
                vsrc (nt[2], nt[3], ro, Src::Bucket, 1.0, 0, (int) c.buckets.size(), p.name); R (nt[0], nt[3], 1e7); R (nt[1], nt[3], 1e8);        // the inputs are gates: next to nothing flows
                c.buckets.push_back ({ nt[0], nt[1], nt[3], k, bias, lim, {}, 0 });
                break;
            }
            case PartType::Optocoupler:
            {
                const double lit = val ("rlit", 1, 1e8), dark = val ("rdark", 100, 1e10), rise = val ("rise", 1e-3, 1e9), strike = val ("strike", 1, 1000), burn = val ("burn", 0.5, 1000), rl = val ("rlamp", 1, 1e6);
                if (bad) break;
                if (burn >= strike) { error (p, "A neon lamp has to strike at a higher voltage than it burns at."); break; }
                if (lit >= dark) { error (p, "The LDR has to have less resistance in the light than in the dark."); break; }
                Device d (Dev::Opto, port (nt[0], nt[1])); port (nt[2], nt[3]);
                d.part = p.name; d.k[0] = burn; d.k[1] = 1 / rl; d.k[2] = strike; d.k[3] = 1 / lit; d.k[4] = 1 / dark; d.k[5] = 1e3 * rise; d.st[0] = d.k[4];
                c.devices.push_back (d);
                break;
            }
            case PartType::Tape:
            {
                Circuit::Tape t {}; t.record = nt[0]; t.control = nt[1]; t.ref = nt[2]; auto& q = t.spec; const char* each[] = { "d1", "d2", "d3", "d4" }; for (int k = 0; k < 4; ++k) q.delay[k] = val (each[k], 0, 2);
                q.headSlides = p.get ("moves") == "the record head"; q.at0 = val ("slow", 0.02, 10); q.at1 = val ("fast", 0.02, 10); q.top = val ("top", 500, 40000); q.wow = val ("wow", 0, 10) / 100; q.wowHz = val ("wowhz", 0.01, 100); q.flutter = val ("flutter", 0, 10) / 100;
                const double rr = val ("rrec", 1, 1e7), full = val ("full", 1e-9, 10), rp = val ("rplay", 0.1, 1e6); t.gain = val ("gain", 0, 1000); if (bad) break;
                if (q.headSlides) q.delay[0] = 0;
                if (q.longest() > 4) { error (p, "The longest delay is over 4 seconds."); break; }
                if (! q.headSlides && q.delay[0] < 1e-3) { error (p, "Head 1 needs a delay of at least a millisecond."); break; }
                t.scale = 1 / (rr * full); R (nt[0], nt[2], rr); R (nt[1], nt[2], 1e8);
                for (int k = 0; k < 4; ++k) if (k == 0 || (! q.headSlides && q.delay[k] > 0)) vsrc (nt[(size_t) (3 + k)], nt[2], rp, Src::Tape, 1.0, 0, 4 * (int) c.tapes.size() + k, p.name); else R (nt[(size_t) (3 + k)], nt[2], rp);
                c.tapes.push_back (std::move (t));
                break;
            }
            case PartType::LightCell:
            {
                const double lit = val ("rlit", 1, 1e8), at = val ("vlit", 1e-3, 1e4), law = val ("law", 0.2, 8), dark = val ("rdark", 100, 1e10), attack = val ("attack", 1e-5, 10), release = val ("release", 1e-5, 10), memory = val ("memory", 1e-3, 100), rest = val ("rest", 0, 95), cap = val ("cpanel", 0, 1e-6), leak = val ("rpanel", 1, 1e12);
                if (bad) break;
                if (lit >= dark) { error (p, "The LDR has to have less resistance in the light than in the dark."); break; }
                R (nt[0], nt[1], leak); C (nt[0], nt[1], cap, p.name + ".cp");
                Device d (Dev::Opto, port (nt[0], nt[1])); port (nt[2], nt[3]);         // k[1] = 0: no lamp, the panel is the R and C above
                d.part = p.name; d.k[0] = 1e9; d.k[2] = 1e9; d.k[3] = 1 / lit; d.k[4] = 1 / dark; d.k[6] = 1; d.k[7] = 1 / at; d.k[8] = law; d.k[9] = attack; d.k[10] = release; d.k[11] = memory; d.k[12] = rest / 100; d.st[0] = d.k[4];
                c.devices.push_back (d);
                break;
            }
            case PartType::Ground: case PartType::Label: case PartType::NumTypes: break;
        }
    }

    if (! haveIn)  { diag.push_back ({ true, "", "Add a guitar input so the amp has something to amplify." }); ok = false; }
    if (! haveOut) { diag.push_back ({ true, "", "Add an output probe (usually across the speaker) so there is something to hear." }); ok = false; }
    if (c.ports.size() > 96 || c.nTotal > 400 || c.vars.size() > 256) { diag.push_back ({ true, "", "This circuit is too large to run in real time." }); ok = false; }
    if (! ok) return nullptr;

    for (auto& k : c.cones) k.side = k.minus != 0 ? 0 : k.plus == c.outNode ? 1 : k.plus == c.outRight ? 2 : 0;
    for (auto& ci : c.controlInfos) c.controlValues.push_back (ci.defaultValue);
    c.nn = (int) c.ports.size(); c.ns = (int) c.states.size(); c.nu = (int) c.sources.size(); c.nv = (int) c.vars.size(); c.no = c.stereo() ? 2 : 1;
    c.phase.assign ((size_t) c.nu, 0.0);
#if SOLDER_BATCH_TRIODES
    std::vector<const Device*> triodes;
    for (auto& d : c.devices) if (d.kind == Dev::Triode) triodes.push_back (&d);
    for (size_t t = 0; t < triodes.size(); t += 4)
    {
        TriodeBatch b;                                       // a short last batch repeats its last tube
        for (size_t j = 0; j < 4; ++j) { auto& d = *triodes[std::min (t + j, triodes.size() - 1)]; b.port[j] = d.port; for (size_t k = 0; k < 10; ++k) b.k[k * 4 + j] = d.k[k]; }
        c.triodeBatches.push_back (b);
    }
#endif
    return cp;
}

double Circuit::varConductance (const VarR& r) const
{
    if (r.role == 4) return 1 / (inputOhms + guitarOhms) - 1 / inputOhms;       // next to the input's own resistance, together they are the two in series
    const double x = std::min (1.0, std::max (0.0, controlValues[(size_t) r.control]));
    if (r.role == 2) return ((x > r.threshold) != r.invert) ? 1.0 / r.r : 1.0 / r.offR;
    if (r.role == 5) return (((r.contact >> std::lround (x * r.last)) & 1) != 0) != r.invert ? 1.0 / r.r : 1.0 / r.offR;
    if (r.role == 3) return (int) std::lround (x * r.last) == r.contact ? 1.0 / r.r : 1.0 / r.offR;
    double w = x;                                      // fraction of the track below the wiper
    if (r.taper == 3) w = equalizerTaper (x);
    else if (r.taper != 0 && std::abs (r.mid - 0.5) > 1e-3)
    {
        const double m = std::min (r.mid, 1 - r.mid), b = (1 - m) * (1 - m) / (m * m);   // exponential through (0.5, mid)
        w = r.taper == 1 ? (std::pow (b, x) - 1) / (b - 1) : 1 - (std::pow (b, 1 - x) - 1) / (b - 1);
    }
    const double rmin = std::max (1.0, r.r * 3e-5);
    return 1.0 / (r.r * (r.role == 0 ? 1 - w : w) + rmin);
}

// Dense LU inverse-apply: solves M X = B in place (B is n x m row-major)
static bool denseSolve (std::vector<double>& M, std::vector<double>& B, int n, int m)
{
    for (int c = 0; c < n; ++c)
    {
        int p = c; double best = std::abs (M[(size_t) (c * n + c)]);
        for (int r = c + 1; r < n; ++r) { const double a = std::abs (M[(size_t) (r * n + c)]); if (a > best) { best = a; p = r; } }
        if (best < 1e-18) return false;
        if (p != c) { for (int k = 0; k < n; ++k) std::swap (M[(size_t) (p * n + k)], M[(size_t) (c * n + k)]); for (int k = 0; k < m; ++k) std::swap (B[(size_t) (p * m + k)], B[(size_t) (c * m + k)]); }
        const double inv = 1.0 / M[(size_t) (c * n + c)];
        for (int r = c + 1; r < n; ++r)
        {
            const double f = M[(size_t) (r * n + c)] * inv;
            if (f == 0) continue;
            for (int k = c; k < n; ++k) M[(size_t) (r * n + k)] -= f * M[(size_t) (c * n + k)];
            for (int k = 0; k < m; ++k) B[(size_t) (r * m + k)] -= f * B[(size_t) (c * m + k)];
        }
    }
    for (int c = n - 1; c >= 0; --c)
    {
        const double inv = 1.0 / M[(size_t) (c * n + c)];
        for (int k = 0; k < m; ++k) B[(size_t) (c * m + k)] *= inv;
        for (int r = 0; r < c; ++r) { const double f = M[(size_t) (r * n + c)]; if (f != 0) for (int k = 0; k < m; ++k) B[(size_t) (r * m + k)] -= f * B[(size_t) (c * m + k)]; }
    }
    return true;
}

void Circuit::buildMatrices (double step, double th)
{
    h = step; theta = th;
    const double r = (1 - theta) / theta;
    const int nb = (int) windings.size(), N = nTotal - 1 + nb;          // ground eliminated
    std::vector<double> M ((size_t) (N * N), 0.0);
    auto at = [&] (int i, int j) -> double& { return M[(size_t) (i * N + j)]; };
    auto stamp = [&] (int a, int b, double g) { if (a) at (a-1, a-1) += g; if (b) at (b-1, b-1) += g; if (a && b) { at (a-1, b-1) -= g; at (b-1, a-1) -= g; } };
    for (int i = 0; i < nTotal - 1; ++i) at (i, i) += 1e-12;
    for (auto& c : conds) stamp (c.a, c.b, c.g);
    for (auto& q : gains) if (q.out) { if (q.plus) at (q.out-1, q.plus-1) -= q.g; if (q.minus) at (q.out-1, q.minus-1) += q.g; }
    alpha.assign ((size_t) ns, 0); beta.assign ((size_t) ns, 0);
    for (int i = 0; i < ns; ++i)
    {
        auto& s = states[(size_t) i];
        const double g = s.inductor ? theta * h / s.value : s.value / (theta * h);
        stamp (s.a, s.b, g);
        alpha[(size_t) i] = s.inductor ? 1.0 : -r;
        beta[(size_t) i]  = s.inductor ? -(1 + r) * g : (1 + r) * g;
    }
    varG.resize ((size_t) nv);
    for (int i = 0; i < nv; ++i) { auto& vr = vars[(size_t) i]; varG[(size_t) i] = vr.role >= 2 ? 1e-5 : 2.0 / vr.r; stamp (vr.a, vr.b, varG[(size_t) i]); }
    for (int w = 0; w < nb; ++w)
    {
        auto& wd = windings[(size_t) w]; const int b = nTotal - 1 + w;
        if (wd.a) { at (wd.a-1, b) += 1; at (b, wd.a-1) += 1; }
        if (wd.b) { at (wd.b-1, b) -= 1; at (b, wd.b-1) -= 1; }
        at (b, wd.core-1) -= wd.n; at (wd.core-1, b) -= wd.n;
        at (b, b) -= wd.r;
    }
    const int cols = nn + ns + nu + nv;
    std::vector<double> B ((size_t) (N * cols), 0.0);
    auto inj = [&] (int col, int a, int b) { if (a) B[(size_t) ((a-1) * cols + col)] += 1; if (b) B[(size_t) ((b-1) * cols + col)] -= 1; };
    int col = 0;
    for (auto& p : ports)   inj (col++, p.a, p.b);
    for (auto& s : states)  inj (col++, s.a, s.b);
    for (auto& s : sources) inj (col++, s.a, s.b);
    for (auto& vr : vars)   inj (col++, vr.a, vr.b);
    denseSolve (M, B, N, cols);

    Xfull.assign ((size_t) (nTotal * cols), 0.0);
    std::copy (B.begin(), B.begin() + (nTotal - 1) * cols, Xfull.begin() + cols);

    const int nw = (int) springs.size() + 2 * (int) (buckets.size() + tapes.size());
    nRows = nn + ns + no + nw; nCols = nn + ns + nu;
    const int rowsAll = nRows + nv;
    Z0.assign ((size_t) (rowsAll * cols), 0.0);
    auto X = [&] (int nd, int cc) { return Xfull[(size_t) (nd * cols + cc)]; };
    auto row = [&] (int rr, int a, int b) { for (int cc = 0; cc < cols; ++cc) Z0[(size_t) (cc * rowsAll + rr)] = X (a, cc) - X (b, cc); };
    int rr = 0;
    for (auto& p : ports)  row (rr++, p.a, p.b);
    for (auto& s : states) row (rr++, s.a, s.b);
    row (rr++, outNode, 0); if (stereo()) row (rr++, outRight, 0);
    for (auto& s : springs) row (rr++, s.senseA, s.senseB);
    for (auto& b : buckets) { row (rr++, b.in, b.ref); row (rr++, b.control, b.ref); }
    for (auto& t : tapes) { row (rr++, t.record, t.ref); row (rr++, t.control, t.ref); }
    for (auto& vr : vars)  row (rr++, vr.a, vr.b);

    stride = (nRows + 7) & ~7; nStride = (nn + 7) & ~7;
    Z.assign ((size_t) (stride * nCols), 0.0);
    Znn.assign ((size_t) (nStride * nn), 0.0); ZnnCol = Znn; zAct = Znn; active.assign ((size_t) nn, 0); zMax.assign ((size_t) nn, 0.0);
    J.assign ((size_t) nCols, 0.0); Jv.assign ((size_t) nv, 0.0); y.assign ((size_t) stride, 0.0);
    v.resize ((size_t) nStride, 0.0); vPrev.resize ((size_t) nStride, 0.0); vPrev2.resize ((size_t) nStride, 0.0); cur.resize ((size_t) nStride, 0.0); tmpV.assign ((size_t) nStride, 0.0); vBase = tmpV; vStep = tmpV; vGood = tmpV; portWeight.assign ((size_t) nStride, 1.0);
    for (auto& d : devices) if (d.kind == Dev::Opto) portWeight[(size_t) d.port] = portWeight[(size_t) d.port + 1] = 0.02; else if (d.kind == Dev::Triode || d.kind == Dev::Remote || d.kind == Dev::Pentode) { portWeight[(size_t) d.port + 1] = 0.02; if (d.kind == Dev::Pentode) portWeight[(size_t) d.port + 2] = 0.1; }
    D.assign ((size_t) (nn * 3), 0.0); A.assign ((size_t) (nStride * nn), 0.0); rhs.assign ((size_t) nStride, 0.0); perm.assign ((size_t) nn, 0);
    Kv.assign ((size_t) (nv * nv * 3 + nv * (nCols + 1) + 1), 0.0);
    controlsDirty = true;
    applyControls();
}

void Circuit::setControl (int i, double x) noexcept
{
    if (i >= 0 && i < (int) controlValues.size() && controlValues[(size_t) i] != x) { controlValues[(size_t) i] = x; controlsDirty = true; }
}

// Woodbury update of the reduced matrix for the current pot positions
void Circuit::applyControls() noexcept
{
    if (! controlsDirty) return;
    controlsDirty = false;
    const int rowsAll = nRows + nv, vc = nCols, vr = nRows;
    double* W = Kv.data();                 // nv x nv work: I + Zvv*dG
    double* Kt = W + nv * nv;              // K = dG * W^-1  (nv x nv)
    double* T = Kt + nv * nv * 2;          // K * Z0[v,:]    (nv x nCols)
    if (nv > 0)
    {
        double dG[256];
        const int m = std::min (nv, 256);
        for (int i = 0; i < m; ++i) dG[i] = varConductance (vars[(size_t) i]) - varG[(size_t) i];
        // Solve (I + Zvv dG) x = e_j
        double* Inv = Kt + nv * nv;
        for (int i = 0; i < nv; ++i) for (int j = 0; j < nv; ++j) { W[i * nv + j] = (i == j ? 1.0 : 0.0) + Z0[(size_t) ((vc + j) * rowsAll + vr + i)] * dG[j]; Inv[i * nv + j] = i == j ? 1.0 : 0.0; }
        for (int c = 0; c < nv; ++c)
        {
            int p = c; for (int r = c + 1; r < nv; ++r) if (std::abs (W[r * nv + c]) > std::abs (W[p * nv + c])) p = r;
            if (p != c) for (int k = 0; k < nv; ++k) { std::swap (W[p * nv + k], W[c * nv + k]); std::swap (Inv[p * nv + k], Inv[c * nv + k]); }
            const double f = 1.0 / W[c * nv + c];
            for (int k = 0; k < nv; ++k) { W[c * nv + k] *= f; Inv[c * nv + k] *= f; }
            for (int r = 0; r < nv; ++r) if (r != c) { const double g = W[r * nv + c]; if (g != 0) for (int k = 0; k < nv; ++k) { W[r * nv + k] -= g * W[c * nv + k]; Inv[r * nv + k] -= g * Inv[c * nv + k]; } }
        }
        for (int i = 0; i < nv; ++i) for (int j = 0; j < nv; ++j) Kt[i * nv + j] = dG[i] * Inv[i * nv + j];
        for (int c = 0; c < nCols; ++c)
            for (int i = 0; i < nv; ++i) { double s = 0; for (int j = 0; j < nv; ++j) s += Kt[i * nv + j] * Z0[(size_t) (c * rowsAll + vr + j)]; T[i * nCols + c] = s; }
    }
    for (int c = 0; c < nCols; ++c)
    {
        double* SOLDER_RESTRICT z = &Z[(size_t) (c * stride)];
        const double* z0 = &Z0[(size_t) (c * rowsAll)];
        for (int r = 0; r < nRows; ++r) z[r] = z0[r];
        for (int i = 0; i < nv; ++i)
        {
            const double t = T[i * nCols + c];
            if (t == 0) continue;
            const double* SOLDER_RESTRICT zv = &Z0[(size_t) ((vc + i) * rowsAll)];
            for (int r = 0; r < nRows; ++r) z[r] -= zv[r] * t;
        }
    }
    for (int i = 0; i < nn; ++i) for (int j = 0; j < nn; ++j) ZnnCol[(size_t) (j * nStride + i)] = Znn[(size_t) (i * nStride + j)] = Z[(size_t) (j * stride + i)];
    numActive = -1;                         // zAct is out of date
    if (guitarSource >= 0)
    {
        sources[(size_t) guitarSource].amp = 1 / (inputOhms + guitarOhms); guitarRow.resize ((size_t) nCols);       // sized by the first call, when the circuit is prepared
        const double *x = &Xfull[(size_t) (guitarNode * (nCols + nv))], *T = Kv.data() + 3 * nv * nv;
        for (int c = 0; c < nCols; ++c) { double s = x[c]; for (int i = 0; i < nv; ++i) s -= x[nCols + i] * T[i * nCols + c]; guitarRow[(size_t) c] = s; }
    }
    for (int i = 0; i < nn; ++i) zMax[(size_t) i] = std::abs (Znn[(size_t) (i * nStride + i)]);
}

void Circuit::savePhysical()
{
    if (J.empty() || h == 0) return;
    const double r = (1 - theta) / theta;
    for (int i = 0; i < ns; ++i)
    {
        const double vl = y[(size_t) (nn + i)], g = std::abs (beta[(size_t) i]) / (1 + r);
        states[(size_t) i].phys = states[(size_t) i].inductor ? -J[(size_t) (nn + i)] - r * g * vl : vl;
    }
}
void Circuit::loadPhysical()
{
    const double r = (1 - theta) / theta;
    for (int i = 0; i < ns; ++i)
    {
        auto& s = states[(size_t) i];
        const double g = std::abs (beta[(size_t) i]) / (1 + r);
        J[(size_t) (nn + i)] = s.inductor ? -s.phys : g * s.phys;
        y[(size_t) (nn + i)] = s.inductor ? 0 : s.phys;
    }
    for (auto& d : devices) if (d.kind == Dev::Core) d.st[0] = states[(size_t) d.k[2]].phys * d.k[3];     // flux = Lm * magnetising current
    Jused = J;
}

void Circuit::prepare (double fs, double th)
{
    savePhysical();
    sampleRate = fs;
    buildMatrices (1.0 / fs, th);
    loadPhysical();
    for (auto& s : springs) { s.dsp.prepare (fs, s.decay); s.out = 0; }
    for (auto& b : buckets) { b.dsp.prepare (fs, b.clock, b.limit); b.out = b.bias; }
    for (auto& t : tapes) { t.dsp.prepare (fs, t.spec); std::fill (std::begin (t.out), std::end (t.out), 0.0); }
    snapJ = J;
    samples = iterations = 0; badStreak = 0;
}

void Circuit::warmUp (double seconds)
{
    const double fs = sampleRate, th = theta;
    setMains (mainsWanted, true);
    savePhysical();
    for (auto& s : springs) s.dsp.prepare (4000, s.decay);
    for (auto& b : buckets) b.dsp.prepare (4000, b.clock, b.limit);
    for (auto& t : tapes) t.dsp.prepare (4000, t.spec);
    buildMatrices (1.0 / 4000, 1.0);
    loadPhysical();
    const int n = (int) (seconds * 4000);
    for (int i = 0; i < n; ++i) { supplyRamp = std::min (1.0, (i + 1) / 800.0); process (0.0); }
    supplyRamp = 1;
    savePhysical();
    buildMatrices (1.0 / fs, th);
    loadPhysical();
    for (auto& s : springs) { s.dsp.prepare (fs, s.decay); s.out = 0; }
    for (auto& b : buckets) { b.dsp.prepare (fs, b.clock, b.limit); b.out = b.bias; }
    for (auto& t : tapes) { t.dsp.prepare (fs, t.spec); std::fill (std::begin (t.out), std::end (t.out), 0.0); }
    for (int i = 0; i < (int) (fs * 0.1); ++i) process (0.0);
    for (auto& t : tapes) { t.dsp.prepare (fs, t.spec); std::fill (std::begin (t.out), std::end (t.out), 0.0); }        // what switching on wrote on the tape would come round again and again
    snapJ = J;
    samples = iterations = failures = 0;
}

std::map<std::string, double> Circuit::electricalState() const
{
    std::map<std::string, double> m;
    const double r = (1 - theta) / theta;
    for (int i = 0; i < ns; ++i)
    {
        const double vl = y[(size_t) (nn + i)], g = std::abs (beta[(size_t) i]) / (1 + r);
        m[states[(size_t) i].key] = states[(size_t) i].inductor ? -J[(size_t) (nn + i)] - r * g * vl : vl;
    }
    for (auto& d : devices) if (d.kind == Dev::Opto) { m[d.part + ".light"] = d.st[0]; m[d.part + ".lit"] = d.st[1]; }
    return m;
}

Circuit::Snapshot Circuit::snapshot() const
{
    Snapshot s; s.elements.resize ((size_t) ns); s.devices.resize (devices.size()); s.phases.assign ((size_t) nu, 0.0);
    s.springs.assign (springs.size(), nullptr); s.springOut.assign (springs.size(), 0.0); s.buckets.assign (buckets.size(), nullptr); s.bucketOut.assign (buckets.size(), 0.0); s.tapes.assign (tapes.size(), nullptr); s.cones.assign (cones.size(), {});
    std::map<std::string, int> seen; for (auto& e : states) s.names.push_back (std::hash<std::string>() (e.key + "#" + std::to_string (seen[e.key]++)));
    return s;
}

bool Circuit::Snapshot::take (const Snapshot& o) noexcept
{
    if (o.devices.size() != devices.size() || o.phases.size() != phases.size() || o.springs.size() != springs.size() || o.buckets.size() != buckets.size() || o.tapes.size() != tapes.size() || o.cones.size() != cones.size()) return false;
    mains = o.mains; heat = o.heat;
    size_t at = 0; const size_t m = o.names.size();       // both lists are in the same order but for the odd one, so the next is nearly always the right one
    for (size_t i = 0; i < names.size(); ++i) { elements[i] = {}; for (size_t n = 0; n < m; ++n) { const size_t j = (at + n) % m; if (o.names[j] == names[i]) { elements[i] = o.elements[j]; at = j + 1; break; } } }
    std::copy (o.devices.begin(), o.devices.end(), devices.begin()); std::copy (o.phases.begin(), o.phases.end(), phases.begin()); std::copy (o.springs.begin(), o.springs.end(), springs.begin()); std::copy (o.buckets.begin(), o.buckets.end(), buckets.begin()); std::copy (o.tapes.begin(), o.tapes.end(), tapes.begin());
    std::copy (o.springOut.begin(), o.springOut.end(), springOut.begin()); std::copy (o.bucketOut.begin(), o.bucketOut.end(), bucketOut.begin()); std::copy (o.cones.begin(), o.cones.end(), cones.begin());
    return true;
}

void Circuit::alignWith (const Circuit& w)
{
    // The n-th of its name here is the n-th of its name there: a part can be made of several elements
    auto match = [] (const auto& mine, const auto& theirs, auto name)
    {
        std::vector<int> at; std::map<std::string, int> seen;
        for (auto& m : mine) { const std::string n = name (m); int skip = seen[n]++, found = -1; for (size_t i = 0; i < theirs.size() && found < 0; ++i) if (name (theirs[i]) == n && skip-- == 0) found = (int) i; at.push_back (found); }
        return at;
    };
    place.states = match (states, w.states, [] (const State& s) { return s.key; });
    place.devices = match (devices, w.devices, [] (const Device& d) { return d.part + "/" + std::to_string ((int) d.kind); });
    place.sources = match (sources, w.sources, [] (const Source& s) { return s.part + "/" + std::to_string ((int) s.kind); });
    place.cones = match (cones, w.cones, [] (const Cone& k) { return k.part; });
    place.springs.assign (springs.size(), -1); place.buckets.assign (buckets.size(), -1); place.tapes.assign (tapes.size(), -1);
    for (size_t i = 0; i < sources.size(); ++i) if (const int k = place.sources[i]; k >= 0) { auto& s = sources[i]; if (s.kind == Src::Spring) place.springs[(size_t) s.index] = w.sources[(size_t) k].index; if (s.kind == Src::Bucket) place.buckets[(size_t) s.index] = w.sources[(size_t) k].index; if (s.kind == Src::Tape) place.tapes[(size_t) s.index / 4] = w.sources[(size_t) k].index / 4; }
}

void Circuit::save (Snapshot& s) const noexcept
{
    const double r = (1 - theta) / theta;
    for (int i = 0; i < ns; ++i) if (const int k = place.states[(size_t) i]; k >= 0)
    {
        const double u = y[(size_t) (nn + i)], g = std::abs (beta[(size_t) i]) / (1 + r), j = J[(size_t) (nn + i)];
        s.elements[(size_t) k] = { u, states[(size_t) i].inductor ? -j - r * g * u : (j - g * u) / r };
    }
    for (size_t i = 0; i < devices.size(); ++i) if (const int k = place.devices[i]; k >= 0)
    {
        auto& d = devices[i]; auto& q = s.devices[(size_t) k]; const int n = std::min (3, nn - d.port);
        for (int c = 0; c < n; ++c) { q.v[c] = v[(size_t) (d.port + c)]; q.i[c] = cur[(size_t) (d.port + c)]; }        // a device with fewer ports takes its neighbour's along, and leaves them when loading
        q.st[0] = d.st[0] - (d.kind == Dev::Core ? (1 - theta) * h * q.v[0] : 0); q.st[1] = d.st[1];
        q.avg[0] = d.avgV; q.avg[1] = d.avgI; q.avg[2] = d.avgS; q.avg[3] = d.avgP; q.rail[0] = d.rail[0]; q.rail[1] = d.rail[1];
    }
    s.mains = mains; s.heat = heat;
    for (int i = 0; i < nu; ++i) if (const int k = place.sources[(size_t) i]; k >= 0) s.phases[(size_t) k] = phase[(size_t) i];
    for (size_t i = 0; i < springs.size(); ++i) if (const int k = place.springs[i]; k >= 0) { s.springs[(size_t) k] = &springs[i].dsp; s.springOut[(size_t) k] = springs[i].out; }
    for (size_t i = 0; i < buckets.size(); ++i) if (const int k = place.buckets[i]; k >= 0) { s.buckets[(size_t) k] = &buckets[i].dsp; s.bucketOut[(size_t) k] = buckets[i].out; }
    for (size_t i = 0; i < tapes.size(); ++i) if (const int k = place.tapes[i]; k >= 0) s.tapes[(size_t) k] = &tapes[i].dsp;
    for (size_t i = 0; i < cones.size(); ++i) if (const int k = place.cones[i]; k >= 0) s.cones[(size_t) k] = cones[i].now;
}

void Circuit::load (const Snapshot& s) noexcept
{
    const double r = (1 - theta) / theta;
    for (int i = 0; i < ns; ++i) if (const int k = place.states[(size_t) i]; k >= 0)
    {
        const auto& e = s.elements[(size_t) k]; const double g = std::abs (beta[(size_t) i]) / (1 + r);
        J[(size_t) (nn + i)] = states[(size_t) i].inductor ? -e.amps - r * g * e.volts : g * e.volts + r * e.amps; y[(size_t) (nn + i)] = e.volts;
    }
    for (size_t i = 0; i < devices.size(); ++i) if (const int k = place.devices[i]; k >= 0)
    {
        auto& d = devices[i]; auto& q = s.devices[(size_t) k]; const int n = std::min (3, (i + 1 < devices.size() ? devices[i + 1].port : nn) - d.port);
        for (int c = 0; c < n; ++c) { const auto at = (size_t) (d.port + c); v[at] = vPrev[at] = vPrev2[at] = q.v[c]; cur[at] = q.i[c]; J[at] = -q.i[c]; }
        d.st[0] = q.st[0] + (d.kind == Dev::Core ? (1 - theta) * h * q.v[0] : 0); d.st[1] = q.st[1];
        d.avgV = q.avg[0]; d.avgI = q.avg[1]; d.avgS = q.avg[2]; d.avgP = q.avg[3]; if (d.kind == Dev::OpAmp) { d.rail[0] = q.rail[0]; d.rail[1] = q.rail[1]; if (d.k[6] > 0) moveRails (d); }
    }
    mains = s.mains; heat = s.heat; applyMains();
    for (int i = 0; i < nu; ++i) if (const int k = place.sources[(size_t) i]; k >= 0) phase[(size_t) i] = s.phases[(size_t) k];
    for (size_t i = 0; i < springs.size(); ++i) if (const int k = place.springs[i]; k >= 0 && s.springs[(size_t) k] != nullptr) { springs[i].dsp.takeOver (*s.springs[(size_t) k]); springs[i].out = s.springOut[(size_t) k]; }
    for (size_t i = 0; i < buckets.size(); ++i) if (const int k = place.buckets[i]; k >= 0 && s.buckets[(size_t) k] != nullptr) { buckets[i].dsp.takeOver (*s.buckets[(size_t) k]); buckets[i].out = s.bucketOut[(size_t) k]; }
    for (size_t i = 0; i < tapes.size(); ++i) if (const int k = place.tapes[i]; k >= 0 && s.tapes[(size_t) k] != nullptr) tapes[i].dsp.takeOver (*s.tapes[(size_t) k]);
    for (size_t i = 0; i < cones.size(); ++i) if (const int k = place.cones[i]; k >= 0) cones[i].resume (s.cones[(size_t) k], h);
    std::copy (J.begin(), J.end(), Jused.begin()); badStreak = 0;
}

double Circuit::mainsPhase() const
{
    for (int i = 0; i < nu; ++i) if (sources[(size_t) i].kind == Src::AC) return phase[(size_t) i];
    return 0;
}

void Circuit::reset() noexcept
{
    std::copy (snapJ.begin(), snapJ.end(), J.begin());
    std::fill (v.begin(), v.end(), 0.0); vPrev = v; vPrev2 = v;
    for (auto& k : cones) k.now = {};
    for (auto& d : devices) { d.avgV = d.avgI = d.avgS = d.avgP = 0; if (d.kind == Dev::Core || d.kind == Dev::OpAmp) d.st[0] = d.st[1] = 0; else if (d.kind == Dev::Opto) { d.st[0] = d.k[4]; d.st[1] = 0; } if (d.kind == Dev::OpAmp && d.k[6] > 0) restRails (d, mains); }
}

void Circuit::setMains (double x, bool now) noexcept
{
    mainsWanted = std::min (2.0, std::max (0.0, x));
    if (now) { mains = heat = mainsWanted; applyMains(); for (auto& d : devices) if (d.kind == Dev::OpAmp && d.k[6] > 0) restRails (d, mains); }
}

void Circuit::setMainsHz (double hz) noexcept
{
    if (hz == lineHz) return;
    lineHz = hz;
    for (auto& s : sources) if (s.drawnHz > 0) s.freq = hz > 0 ? hz : s.drawnHz;
}

void Circuit::followMains (double seconds) noexcept
{
    auto glide = [&] (double& x, double to, double time) { x += (to - x) * (1 - std::exp (-seconds / time)); if (std::abs (to - x) < 1e-5) x = to; };
    glide (mains, mainsWanted, 0.03); glide (heat, mains, 6.0);       // a warm cathode takes seconds to change its temperature
    applyMains();
}

// What cooler or hotter heaters do. Near the working point it is as if the cathode's voltage had moved: 0.2 V for 20 % (Valley and Wallman, Vacuum Tube
// Amplifiers). Well below it, the cathode can't supply the peaks: its temperature goes with the 0.4th power of the voltage, and emission falls to a third for every
// 10 % of temperature. How much a tube can emit when fully warm, 0.1 A per watt of plate rating and 3 A for a rectifier, is an estimate.
void Circuit::applyMains() noexcept
{
    const double shift = heat - 1, emission = std::pow (3.0, 10 * (std::pow (std::max (heat, 0.05), 0.4) - 1)), missing = std::min (1e6, std::max (0.0, 1 / emission - 1));
    for (auto& d : devices)
    {
        if (d.kind == Dev::Triode || d.kind == Dev::Remote) d.k[9] = shift;
        else if (d.kind == Dev::Pentode) { d.k[11] = shift; d.k[12] = missing / (0.1 * d.pmax * (double) (1 + d.twins.size())); }
        else if (d.kind == Dev::VacDiode) d.k[1] = d.k[0] > 0.1 ? 0 : missing / 3.0;          // the solid-state plug-in has no heater
        else if (d.kind == Dev::OpAmp && d.follows && d.k[6] <= 0) restRails (d, mains);
    }
    for (auto& b : triodeBatches) for (int j = 0; j < 4; ++j) b.k[36 + j] = shift;
}

// ---------------------------------------------------------------------------------------------------
// Device equations. v/i are the device's port voltages/currents, D its small-signal conductances (row-major, 3 wide).
// Junction exponential that continues along its tangent above a very large current, so it can't overflow.
// k[4] = the voltage where that starts, k[5] = the current there. Stateless, which keeps the line search honest.
static SOLDER_INLINE void junction (double v, double is, double k, double vmax, double imax, double& i, double& g) noexcept
{
    if (v > vmax) { g = imax * k; i = imax + g * (v - vmax) - is; return; }
    const double e = is * fexp (v * k);
    g = e * k + 1e-12; i = e - is + 1e-12 * v;
}

SOLDER_INLINE void gridCurrent (double vg, double gg, double cg, double xi, double& i, double& di) noexcept
{
    double sp, sg;
    softplus (cg * vg, sp, sg);
    if (sp < 1e-9) { i = 0; di = 0; return; }
    const double q = sp / cg;
    i = gg * fexp (xi * flog (q));
    di = i * xi * sg / q;
}

static constexpr double opW = 0.6;       // weight of the new sample in the op-amp's integrator: near the trapezoidal rule's accuracy, but damped
void Circuit::evalDevice (Device& d, const double* pv, double* i, double* Dm, int) noexcept
{
    const double* k = d.k;
    switch (d.kind)
    {
        case Dev::Triode:
        {
            const double vg = pv[0] + k[9], vp = pv[1];
            gridCurrent (vg, k[6], k[7], k[8], i[0], Dm[0]);
            Dm[1] = 0;
            if (vp <= 0) { i[1] = vp * 1e-9; Dm[3] = 0; Dm[4] = 1e-9; return; }
            const double q2 = k[4] + vp * vp, q = std::sqrt (q2), iq = 1.0 / q, ve = vg + k[5];
            double sp, sg;
            softplus (k[3] * (k[0] + ve * iq), sp, sg);
            const double E = vp * sp / k[3];
            if (E < 1e-12) { i[1] = vp * 1e-9; Dm[3] = 0; Dm[4] = 1e-9; return; }
            const double ip = k[2] * fexp (k[1] * flog (E)), s = k[1] * ip / E;
            i[1] = ip + vp * 1e-9;
            Dm[3] = s * vp * sg * iq;
            Dm[4] = s * (sp / k[3] - vp * vp * ve * sg * iq * iq * iq) + 1e-9;
            return;
        }
        case Dev::Pentode:
        {
            const double vg = pv[0] + k[11], vp = pv[1], vs = pv[2];
            gridCurrent (vg, k[8], k[9], k[10], i[0], Dm[0]);
            for (int n = 1; n < 9; ++n) Dm[n] = 0;
            i[1] = vp * 1e-9; i[2] = vs * 1e-9; Dm[4] = Dm[8] = 1e-9;
            if (vs <= 1e-3) return;
            const double is = 1.0 / vs;
            double sp, sg;
            softplus (k[3] * (k[0] + vg * is), sp, sg);
            const double E = vs * sp / k[3];
            if (E < 1e-12) return;
            double I0 = fexp (k[1] * flog (E)), dI = k[1] * I0 / E, dFade = 0;
            // With the grid positive the formula still gives current at no screen voltage, and none just below it. A triode-connected tube
            // driven hard gets there, so the current fades out over the last few volts instead of jumping.
            if (vs < 4) { const double u = vs * 0.25, f = u * u * (3 - 2 * u); dFade = I0 * 1.5 * u * (1 - u); I0 *= f; dI *= f; }
            const double dEg = sg, dEs = sp / k[3] - vg * sg * is;
            const double x = vp > 0 ? vp * k[4] : 0, at = std::atan (x), dat = vp > 0 ? k[4] / (1 + x * x) : 0;
            const double lam = 1 + k[5] * (vp > 0 ? vp : 0), fp = at * lam, dfp = dat * lam + (vp > 0 ? at * k[5] : 0);
            const double fs = 1 + k[7] * (1 - at * (2 / pi)), dfs = -k[7] * (2 / pi) * dat;
            i[1] += k[2] * I0 * fp;  Dm[3] = k[2] * dI * dEg * fp; Dm[4] += k[2] * I0 * dfp; Dm[5] = k[2] * dI * dEs * fp;
            i[2] += k[6] * I0 * fs;  Dm[6] = k[6] * dI * dEg * fs; Dm[7] = k[6] * I0 * dfs;  Dm[8] += k[6] * dI * dEs * fs;
            if (dFade > 0) { Dm[5] += k[2] * dFade * fp; Dm[8] += k[6] * dFade * fs; }
            if (k[12] > 0)      // a cool cathode runs out of electrons
            {
                const double q = 1 / (1 + k[12] * (i[1] + i[2])), w = q * q * k[12]; const double sum[] = { Dm[3] + Dm[6], Dm[4] + Dm[7], Dm[5] + Dm[8] };
                for (int n = 0; n < 3; ++n) { Dm[3 + n] = Dm[3 + n] * q - i[1] * w * sum[n]; Dm[6 + n] = Dm[6 + n] * q - i[2] * w * sum[n]; }
                i[1] *= q; i[2] *= q;
            }
            return;
        }
        case Dev::VacDiode:
        {
            const double x = pv[0];
            if (x > 0) { const double s = std::sqrt (x); i[0] = k[0] * x * s + 1e-9 * x; Dm[0] = 1.5 * k[0] * s + 1e-9; if (k[1] > 0) { const double q = 1 / (1 + k[1] * i[0]); i[0] *= q; Dm[0] *= q * q; } }
            else { i[0] = 1e-9 * x; Dm[0] = 1e-9; }
            return;
        }
        case Dev::Diode:
            junction (pv[0], k[0], k[1], k[4], k[5], i[0], Dm[0]);
            return;
        case Dev::BJT:
        {
            double If, Ir, gf, gr;
            junction (pv[0], k[0], k[1], k[4], k[5], If, gf); junction (pv[1], k[0], k[1], k[4], k[5], Ir, gr);
            i[0] = If * k[2] - Ir;  Dm[0] = gf * k[2]; Dm[1] = -gr;
            i[1] = Ir * k[3] - If;  Dm[3] = -gf;       Dm[4] = gr * k[3];
            return;
        }
        case Dev::JFET:
        {
            double vgs = pv[0], vds = pv[1];
            const bool rev = vds < 0;
            if (rev) { vgs -= vds; vds = -vds; }
            const double ov = vgs - k[1];
            double id = 0, gm = 0, gd = 0;
            if (ov > 0)
            {
                const double l = 1 + k[2] * vds;
                if (vds < ov) { id = k[0] * vds * (2 * ov - vds) * l; gm = 2 * k[0] * vds * l; gd = 2 * k[0] * (ov - vds) * l + k[0] * vds * (2 * ov - vds) * k[2]; }
                else          { id = k[0] * ov * ov * l;             gm = 2 * k[0] * ov * l;  gd = k[0] * ov * ov * k[2]; }
            }
            i[0] = 1e-12 * pv[0]; Dm[0] = 1e-12; Dm[1] = 0;
            if (! rev) { i[1] = id + 1e-9 * vds; Dm[3] = gm; Dm[4] = gd + 1e-9; }
            else       { i[1] = -id - 1e-9 * vds; Dm[3] = -gm; Dm[4] = gm + gd + 1e-9; }
            return;
        }
        case Dev::OpAmp:
        {
            // Input pair -> compensation capacitor -> output. The capacitor's voltage (st[0], relative to mid-supply) moves at
            // most at the slew rate, and stops softly at the rails. st[1] = the previous drive.
            const double t = std::tanh (k[0] * pv[0]), lossy = 1 / (1 + h * k[2]), u = (d.st[0] + h * k[1] * (opW * t + (1 - opW) * d.st[1])) * lossy, a = std::abs (u), w = std::min (0.25, 0.1 * k[4]), knee = k[4] - w;
            double x = u, s = 1; if (a > knee) { const double q = std::tanh ((a - knee) / w); x = std::copysign (knee + w * q, u); s = 1 - q * q; }
            i[0] = 0; Dm[0] = 0; Dm[1] = 0;
            i[1] = -k[5] * (x + k[3]); Dm[3] = -k[5] * s * lossy * h * opW * k[1] * k[0] * (1 - t * t); Dm[4] = 0;
            return;
        }
        case Dev::Core:
        {
            const double ht = h * theta, lam = d.st[0] + ht * pv[0], x = lam / k[0], x2 = x * x, x6 = x2 * x2 * x2;
            i[0] = k[1] * x6 * x; Dm[0] = 7 * k[1] * x6 / k[0] * ht;
            return;
        }
        case Dev::Opto:
        {
            // st[1] = how far the gas is ionised, st[0] = the LDR's conductance. Both hold still within a sample.
            const double over = std::abs (pv[0]) - k[0], g = over > 0 ? d.st[1] * k[1] : 0;
            i[0] = std::copysign (g * over, pv[0]) + 1e-9 * pv[0]; Dm[0] = g + 1e-9; Dm[1] = 0;
            i[1] = d.st[0] * pv[1]; Dm[3] = 0; Dm[4] = d.st[0];
            return;
        }
        case Dev::Remote:
        {
            // A remote-cutoff triode, whose grid is wound unevenly: the current never quite stops, it only gets smaller and smaller. The
            // equation is Raffensperger's, fitted to the 6386's data sheet (DAFx 2012): Ia = k vp^ep / ((g0 - g1 vg)^eg (s0 + exp (-s1 vp - s2 vg)))
            const double vg = pv[0] + k[9], vp = pv[1]; gridCurrent (vg, k[6], k[7], k[8], i[0], Dm[0]); Dm[1] = 0;
            if (vp <= 1e-3) { i[1] = vp * 1e-9; Dm[3] = 0; Dm[4] = 1e-9; return; }
            constexpr double w = 0.5; double over, dOver; softplus ((k[2] - 0.15 - k[3] * vg) / (w * k[3]), over, dOver); const double b = 0.15 + over * w * k[3], db = -k[3] * dOver;      // well above 0 V the formula has a pole: level off before it
            const double e = fexp (std::min (60.0, -k[11] * vp - k[12] * vg)), s = 1 / (k[10] + e), ip = k[0] * fexp (k[1] * flog (vp) - k[4] * flog (b)) * s;
            i[1] = ip + vp * 1e-9; Dm[3] = ip * (k[12] * e * s - k[4] * db / b); Dm[4] = ip * (k[1] / vp + k[11] * e * s) + 1e-9;
            return;
        }
        case Dev::VCA:
        {
            // Output current = input current x control, which bottoms out softly at zero (about -100 dB). Near a rail the output stage runs out of volts.
            constexpr double soft = 0.0065, w = 0.05, clamp = 0.05;
            double c, dc, over, dOver, under, dUnder; softplus ((pv[1] - k[1]) * k[2] / soft, c, dc); c *= soft;
            softplus ((pv[2] - k[3]) / w, over, dOver); softplus ((k[4] - pv[2]) / w, under, dUnder);
            i[0] = i[1] = 0; for (int n = 0; n < 6; ++n) Dm[n] = 0;
            i[2] = k[0] * pv[0] * c + clamp * w * (over - under);
            Dm[6] = k[0] * c; Dm[7] = k[0] * pv[0] * dc * k[2]; Dm[8] = clamp * (dOver + dUnder);
            return;
        }
    }
}

static SOLDER_INLINE int portsOf (int kind) noexcept { static const int n[] = { 2, 3, 1, 1, 2, 2, 2, 1, 2, 3, 2 }; return n[kind]; }

// Newton-Raphson on  v = p - Znn * i(v).
// Solved for the port currents: (I + D Z) di = -D F, dv = -F - Z di. A port whose current isn't moving (an idle grid,
// a blocked rectifier, a tube in cutoff, an unsaturated core) has a zero row in D, so it drops out of the system and
// only the conducting ports cost anything. For a clean Princeton that is about 9 unknowns out of 18.
bool Circuit::solve (const double* p) noexcept
{
    const int n = nn, st = nStride;
    double* SOLDER_RESTRICT a = A.data();
    double* SOLDER_RESTRICT F = tmpV.data();
    double* SOLDER_RESTRICT dv = rhs.data();
    double di[128];
    int act[128], rowPort[128], rowPorts[128];
    double prevNorm = 1e300, t = 1.0;
    constexpr int maxIter = 40, lineSearchFrom = 9;

    for (int it = 0; it < maxIter; ++it)
    {
        for (auto& b : triodeBatches) evalTriodes (b.k, b.port, v.data(), cur.data(), D.data());
        for (auto& d : devices) if (d.kind != Dev::Triode || triodeBatches.empty()) evalDevice (d, &v[(size_t) d.port], &cur[(size_t) d.port], &D[(size_t) (d.port * 3)], 0);

        for (int r = 0; r < st; ++r) F[r] = 0;
        gemv (F, ZnnCol.data(), st, n, cur.data());
        for (int r = 0; r < n; ++r) F[r] += v[(size_t) r] - p[r];

        // Full Newton steps nearly always land within a few iterations, overshoot included. If they start cycling
        // instead (a tube flipping between cutoff and grid conduction), switch to a line search on the scaled residual.
        if (it >= lineSearchFrom)
        {
            double norm = 0;
            for (int r = 0; r < n; ++r) { const double w = F[r] * portWeight[(size_t) r]; norm += w * w; }
            if (it > lineSearchFrom && ! (norm < prevNorm) && t > 1e-3)
            {
                t *= 0.4;
                for (int r = 0; r < n; ++r) v[(size_t) r] = vBase[(size_t) r] + t * vStep[(size_t) r];
                ++iterations;
                continue;
            }
            prevNorm = norm; t = 1.0;
        }

        // Rows and columns of I + D Z for the active ports. Which ports are active seldom changes from one step to the next,
        // so their columns of Z are kept side by side in zAct.
        int na = 0;
        bool same = true;
        for (auto& d : devices)
        {
            const int q = d.port, m = portsOf ((int) d.kind);
            for (int k = 0; k < m; ++k)
            {
                const double* dm = &D[(size_t) ((q + k) * 3)];
                double mag = 0;
                for (int j = 0; j < m; ++j) mag += std::abs (dm[j]);
                if (mag * zMax[(size_t) (q + k)] < 1e-5) continue;
                same = same && na < numActive && active[(size_t) na] == q + k;
                rowPort[na] = q; rowPorts[na] = m;
                act[na++] = q + k;
            }
        }
        const int w = (na + 3) & ~3;
        double* SOLDER_RESTRICT za = zAct.data();
        if (! same || na != numActive)
        {
            for (int r = 0; r < n; ++r) { const double* z = &Znn[(size_t) (r * st)]; for (int c = 0; c < na; ++c) za[r * st + c] = z[act[c]]; }
            for (int c = 0; c < na; ++c) active[(size_t) c] = act[c];
            numActive = na;
        }
        auto buildRows = [&]
        {
            for (int r = 0; r < na; ++r)
            {
                const int q = rowPort[r], m = rowPorts[r];
                const double* dm = &D[(size_t) (act[r] * 3)];
                double* SOLDER_RESTRICT ar = a + r * st;
                const double* SOLDER_RESTRICT z0 = za + q * st;
                double f = 0;
                for (int j = 0; j < m; ++j) f -= dm[j] * F[q + j];
                if (m == 1)      for (int c = 0; c < w; ++c) ar[c] = dm[0] * z0[c];
                else if (m == 2) for (int c = 0; c < w; ++c) ar[c] = dm[0] * z0[c] + dm[1] * z0[c + st];
                else             for (int c = 0; c < w; ++c) ar[c] = dm[0] * z0[c] + dm[1] * z0[c + st] + dm[2] * z0[c + 2 * st];
                ar[r] += 1.0;
                di[r] = f;
            }
        };
        buildRows();

        if (! eliminate (a, di, na, st))
        {
            // Needs its rows swapped: start again, taking the largest pivot in each column
            buildRows();
            for (int c = 0; c < na; ++c)
            {
                int pr = c; double best = std::abs (a[c * st + c]);
                for (int r = c + 1; r < na; ++r) { const double t = std::abs (a[r * st + c]); if (t > best) { best = t; pr = r; } }
                if (! (best > 1e-30)) return false;
                if (pr != c) { for (int k = c; k < na; ++k) std::swap (a[pr * st + k], a[c * st + k]); std::swap (di[pr], di[c]); }
                const double inv = 1.0 / a[c * st + c];
                const double* SOLDER_RESTRICT pc = a + c * st;
                const double rc = di[c];
                for (int r = c + 1; r < na; ++r)
                {
                    double* SOLDER_RESTRICT ar = a + r * st;
                    const double f = ar[c] * inv;
                    if (std::abs (f) < 1e-13) continue;
                    for (int k = c + 1; k < na; ++k) ar[k] -= f * pc[k];
                    di[r] -= f * rc;
                }
            }
            for (int r = na - 1; r >= 0; --r)
            {
                double t = di[r];
                const double* ar = a + r * st;
                for (int k = r + 1; k < na; ++k) t -= ar[k] * di[k];
                di[r] = t / ar[r];
            }
        }
        for (int r = 0; r < st; ++r) dv[r] = -F[r];
        {
            int c = 0;
            for (; c + 4 <= na; c += 4)
            {
                const double *SOLDER_RESTRICT z0 = &ZnnCol[(size_t) (act[c] * st)], *SOLDER_RESTRICT z1 = &ZnnCol[(size_t) (act[c+1] * st)], *SOLDER_RESTRICT z2 = &ZnnCol[(size_t) (act[c+2] * st)], *SOLDER_RESTRICT z3 = &ZnnCol[(size_t) (act[c+3] * st)];
                const double x0 = di[c], x1 = di[c+1], x2 = di[c+2], x3 = di[c+3];
                for (int r = 0; r < st; ++r) dv[r] = dv[r] - z0[r] * x0 - z1[r] * x1 - z2[r] * x2 - z3[r] * x3;
            }
            for (; c < na; ++c) { const double x = di[c]; const double* SOLDER_RESTRICT z = &ZnnCol[(size_t) (act[c] * st)]; for (int r = 0; r < st; ++r) dv[r] -= z[r] * x; }
        }

        // Converged when the last step is small enough that the linear prediction i + D dv is exact for audio purposes.
        double worst = 0;
        for (auto& d : devices)
        {
            const int q = d.port, m = portsOf ((int) d.kind);
            const double d0 = std::abs (dv[q]);
            switch (d.kind)
            {
                case Dev::Core:     worst = std::max (worst, d0 * (D[(size_t) (q * 3)] * zMax[(size_t) q] > 1e-5 ? 0.5 : 0.01)); break;
                case Dev::OpAmp:    worst = std::max (worst, d0 * d.k[0] * 300); break;
                case Dev::Opto:     if ((std::abs (v[(size_t) q]) > d.k[0]) != (std::abs (v[(size_t) q] + dv[q]) > d.k[0])) worst = std::max (worst, d0 * 20 * d.st[1]); break;      // straight lines either side of the corner
                case Dev::VCA:      worst = std::max ({ worst, d0 * d.k[0] * std::abs (dv[q + 1] * d.k[2]) * 1e7, std::abs (dv[q + 1] * d.k[2]) * 300, D[(size_t) ((q + 2) * 3 + 2)] > 1e-6 ? std::abs (dv[q + 2]) * 100 : 0.0 }); break;      // exact but for the product, the corner at zero and the rails
                case Dev::VacDiode: if (v[(size_t) q] > -1 || v[(size_t) q] + dv[q] > -1) worst = std::max (worst, d0 * 20); break;
                case Dev::Diode:    if (v[(size_t) q] > -0.5 || v[(size_t) q] + dv[q] > -0.5) worst = std::max (worst, d0 * 500); break;
                default:
                {
                    worst = std::max (worst, d0 * 500);
                    const double t = d.kind == Dev::BJT ? 500 : 33;
                    for (int k = 1; k < m; ++k) worst = std::max (worst, std::abs (dv[q + k]) * t);
                }
            }
        }
        ++iterations;
        double size = 0; for (int r = 0; r < n; ++r) size += std::abs (dv[r]);
        if (! (size < 1e300) || ! (worst < 1e300)) return false;          // max() alone lets a NaN through
        if (worst < 1.0)
        {
            for (int r = 0; r < n; ++r) v[(size_t) r] += dv[r];
            for (int c = 0; c < na; ++c) cur[(size_t) act[c]] += di[c];
            return true;
        }
        if (it < lineSearchFrom)
        {
            // Diodes inside an op-amp's feedback: a full step can throw a junction or the op-amp's input far up its curve, where the
            // slope says nothing about the way back. Take the step in the exponent instead, as SPICE does.
            for (auto& d : devices)
            {
                double& x = dv[d.port]; const double old = v[(size_t) d.port], to = old + x;
                if (d.kind == Dev::Diode && hasOpAmp) { const double vt = 1 / d.k[1]; if (to > 10 * vt && std::abs (x) > 2 * vt) x = (old > 0 ? (1 + x / vt > 0 ? vt * std::log (1 + x / vt) : -0.5 * old) : vt * std::log (to / vt) - old); }
                else if (d.kind == Dev::OpAmp) { const double lim = 0.5 / d.k[0]; if (old * to < 0 && std::abs (old) > 0.02 * lim) x = it < 2 ? -old : -0.5 * old; else if (std::abs (x) > lim) x = std::copysign (lim * (1 + std::log (std::abs (x) / lim)), x); }      // it overshot: stop in the middle, where the op-amp is steepest. If that threw it back out, the answer is in between: halve the distance, or it goes round for ever
            }
        }
        for (int r = 0; r < n; ++r) { vBase[(size_t) r] = v[(size_t) r]; vStep[(size_t) r] = dv[r]; v[(size_t) r] += dv[r]; }
    }
    return false;
}

double Circuit::process (double in) noexcept
{
    ++samples;
    if (++sinceMains >= 32) { if (mains != mainsWanted || heat != mains) followMains (sinceMains * h); sinceMains = 0; }
    // Sources
    for (int i = 0; i < nu; ++i)
    {
        auto& s = sources[(size_t) i];
        double x = 0;
        switch (s.kind)
        {
            case Src::DC: x = s.amp * supplyRamp; if (s.follows) x *= mains; break;
            case Src::In: x = s.amp * in; break;
            case Src::Spring: x = s.amp * springs[(size_t) s.index].out; break;
            case Src::Bucket: x = s.amp * buckets[(size_t) s.index].out; break;
            case Src::Tape: { auto& t = tapes[(size_t) s.index / 4]; x = s.amp * t.gain * t.out[s.index & 3]; break; }
            case Src::Cone: x = s.amp * cones[(size_t) s.index / 2].next (s.index & 1); break;
            case Src::AC:
            {
                double& ph = phase[(size_t) i];
                ph += s.freq * h; if (ph >= 1) ph -= std::floor (ph);
                x = s.amp * supplyRamp * mains * std::sin (2 * pi * ph);
                break;
            }
        }
        J[(size_t) (nn + ns + i)] = x;
    }
    // Everything the linear circuit does with tube currents at zero
    double* SOLDER_RESTRICT yy = y.data();
    std::fill (y.begin(), y.end(), 0.0);
    gemv (yy, Z.data() + nn * stride, stride, nCols - nn, &J[(size_t) nn]);
    // Predict, then solve the nonlinear ports
    for (int r = 0; r < nn; ++r) { const double t = v[(size_t) r]; vPrev2[(size_t) r] = vPrev[(size_t) r]; vPrev[(size_t) r] = t; v[(size_t) r] = 2 * t - vPrev2[(size_t) r]; }
    if (hasOpAmp) for (auto& d : devices) if (d.kind == Dev::OpAmp || d.kind == Dev::Diode) v[(size_t) d.port] = vPrev[(size_t) d.port];      // these jump about: don't extrapolate them
    bool good = solve (yy);
    if (! good)
    {
        // Source stepping: walk from the previous solution to this one in small moves, as SPICE does
        for (int r = 0; r < nn; ++r) v[(size_t) r] = vPrev[(size_t) r];
        for (auto& d : devices) { evalDevice (d, &v[(size_t) d.port], &cur[(size_t) d.port], &D[(size_t) (d.port * 3)], 0); }
        double p0[128], pk[128];
        for (int r = 0; r < nn; ++r) { double q = v[(size_t) r]; for (int c = 0; c < nn; ++c) q += Znn[(size_t) (r * nStride + c)] * cur[(size_t) c]; p0[r] = q; }
        double at = 0, stepSize = 0.1;
        for (int tries = 0; tries < 60 && at < 1; ++tries)
        {
            const double to = std::min (1.0, at + stepSize);
            for (int r = 0; r < nn; ++r) { pk[r] = p0[r] + (yy[r] - p0[r]) * to; vGood[(size_t) r] = v[(size_t) r]; }
            good = solve (pk);
            if (good) { at = to; stepSize *= 1.7; }
            else if (stepSize < 1e-3) break;
            else { stepSize *= 0.25; for (int r = 0; r < nn; ++r) v[(size_t) r] = vGood[(size_t) r]; }
        }
        good = at >= 1;
        if (! good)
        {
            ++failures;
            for (int r = 0; r < nn; ++r) if (! std::isfinite (v[(size_t) r]) || ! std::isfinite (cur[(size_t) r]) || std::abs (v[(size_t) r]) > 1e5) { reset(); return 0; }
            if (++badStreak > 2000) { badStreak = 0; reset(); return 0; }
        }
    }
    if (good) badStreak = 0;
    for (int c = 0; c < nn; ++c) J[(size_t) c] = -cur[(size_t) c];
    gemv (yy, Z.data(), stride, nn, J.data());
    double out = yy[nn + ns];
    if (! std::isfinite (out)) { reset(); ++failures; return 0; }       // before the springs and delay chips hear of it: they would never forget
    // Advance storage elements
    std::copy (J.begin(), J.end(), Jused.begin());
    {
        double* SOLDER_RESTRICT js = &J[(size_t) nn];
        const double* SOLDER_RESTRICT ys = yy + nn;
        for (int i = 0; i < ns; ++i) js[i] = alpha[(size_t) i] * js[i] + beta[(size_t) i] * ys[i];
    }
    double extraRight = 0;
    if (! cones.empty())
    {
        const double r = (1 - theta) / theta; auto amps = [&] (int i) { return -J[(size_t) (nn + i)] - r * std::abs (beta[(size_t) i]) / (1 + r) * yy[nn + i]; };       // through an inductor, now
        for (auto& k : cones) { const double extra = k.advance (amps (k.coilState), amps (k.springState), yy[nn + k.springState], h); if (k.side == 1) out += extra; else if (k.side == 2) extraRight = extra; }
        if (! std::isfinite (out)) { reset(); ++failures; return 0; }
    }
    const double avg = 2.0 * h;                    // ~0.5 s meters
    for (auto& d : devices)
    {
        const double* pv = yy + d.port; const double* pi_ = &cur[(size_t) d.port];
        if (d.kind == Dev::Core) d.st[0] += h * pv[0];      // st[0] = flux + (1-theta)*h*v, the known part of the next step's flux
        else if (d.kind == Dev::OpAmp)
        {
            const double volts = -pi_[1] / d.k[5];
            if (d.k[6] > 0)         // each half of the output stage empties its own filter capacitor, which refills through the supply's resistance
            {
                const double amps = (volts - pv[1]) * d.k[5], fill = h / (d.k[6] * d.k[7]), m = d.follows ? mains : 1;
                for (int q = 0; q < 2; ++q) d.rail[q] = (d.rail[q] + fill * d.k[8 + q] * m - h / d.k[7] * (q == 0 ? std::max (amps, 0.0) : std::min (amps, 0.0))) / (1 + fill);
                moveRails (d);
            }
            d.st[0] = volts - d.k[3]; d.st[1] = std::tanh (d.k[0] * pv[0]);
        }
        else if (d.kind == Dev::Opto && d.k[6] > 0)
        {
            // The panel's light follows the sound, both halves of every wave. The cell answers quickly and lets go in two steps, because
            // some of the carriers are caught on the way and come out slowly: st[1] is how many, and it fills while the cell is lit.
            const double u = std::abs (pv[0]) * d.k[7], light = u > 1e-6 ? d.k[3] * fexp (d.k[8] * flog (u)) : 0, goal = d.k[4] + light + d.k[12] * d.st[1];
            d.st[0] += (goal - d.st[0]) * h / (goal > d.st[0] ? d.k[9] : d.k[10]); d.st[1] += (d.st[0] - d.k[4] - d.st[1]) * h / d.k[11];
        }
        else if (d.kind == Dev::Opto)
        {
            // The lamp strikes at one voltage and goes out when its current has nearly stopped. The gas takes about 50 us to follow.
            const double u = std::abs (pv[0]), to = u > d.k[2] ? 1 : (u < d.k[0] + 0.2 ? 0 : (d.st[1] > 0.5 ? 1 : 0)), amps = std::abs (pi_[0]) - 1e-9 * u;
            d.st[1] = to + (d.st[1] - to) / (1 + h / 50e-6);
            // Light frees carriers in the cell and they recombine in pairs: dg/dt = (goal^2 - g^2) * k. Quick in bright light, slower and slower in the dark.
            double goal = d.k[4]; if (amps > 1e-7) goal += d.k[3] * fexp (0.7 * flog (amps * 1e3));
            const double q = h * d.k[5]; d.st[0] = (std::sqrt (1 + 4 * q * (d.st[0] + q * goal * goal)) - 1) / (2 * q);
        }
        else if (d.kind == Dev::Triode || d.kind == Dev::Remote)  { d.avgV += avg * (pv[1] - d.avgV); d.avgI += avg * (pi_[1] - d.avgI); d.avgP += avg * (pv[1] * pi_[1] - d.avgP); }
        else if (d.kind == Dev::Pentode) { d.avgV += avg * (pv[1] - d.avgV); d.avgI += avg * (pi_[1] - d.avgI); d.avgP += avg * (pv[1] * pi_[1] - d.avgP); d.avgS += avg * (pi_[2] - d.avgS); }
    }
    int rr = nn + ns + no;
    for (auto& s : springs) s.out = 1e-3 * s.gain * 1e3 * s.dsp.process (yy[rr++] / s.senseR);   // mV per mA
    for (auto& b : buckets) { b.out = b.bias + b.dsp.process (yy[rr] - b.bias, yy[rr + 1]); rr += 2; }
    for (auto& t : tapes) { t.dsp.process (yy[rr] * t.scale, yy[rr + 1], t.out); rr += 2; }
    if (stereo()) { lastRight = yy[nn + ns + 1] + extraRight; if (! std::isfinite (lastRight)) lastRight = 0; }
    return out;
}

void Circuit::nodeVoltages (double* out) const noexcept
{
    const int cols = nCols + nv;
    double jv[256];
    const int m = std::min (nv, 256);
    const double* T = Kv.data() + 3 * nv * nv;
    for (int i = 0; i < m; ++i) { double s = 0; for (int c = 0; c < nCols; ++c) s -= T[i * nCols + c] * Jused[(size_t) c]; jv[i] = s; }
    for (int n = 0; n < nNodes; ++n)
    {
        const double* x = &Xfull[(size_t) (n * cols)];
        double s = 0;
        for (int c = 0; c < nCols; ++c) s += x[c] * Jused[(size_t) c];
        for (int i = 0; i < m; ++i) s += x[nCols + i] * jv[i];
        out[n] = s;
    }
}

double Circuit::probe (int n) const noexcept
{
    if (n <= 0 || n >= nNodes) return 0;
    const int cols = nCols + nv;
    const double* x = &Xfull[(size_t) (n * cols)];
    const double* T = Kv.data() + 3 * nv * nv;
    double s = 0;
    for (int c = 0; c < nCols; ++c) s += x[c] * Jused[(size_t) c];
    for (int i = 0; i < nv; ++i) { double q = 0; for (int c = 0; c < nCols; ++c) q -= T[i * nCols + c] * Jused[(size_t) c]; s += x[nCols + i] * q; }
    return s;
}

double Circuit::inputAmps (double in) const noexcept
{
    double v = 0; for (size_t c = 0; c < guitarRow.size(); ++c) v += guitarRow[c] * Jused[c];
    return (in - v) / (inputOhms + guitarOhms);
}

void Circuit::tubeReadings (std::vector<TubeReading>& out) const
{
    auto tube = [] (const Device& d) { return d.kind == Dev::Triode || d.kind == Dev::Pentode; };
    size_t n = 0;
    for (auto& d : devices) if (tube (d)) n += 1 + d.twins.size();
    if (out.size() != n)                                // first call only
    {
        out.clear();
        for (auto& d : devices) if (tube (d)) { TubeReading t; t.part = d.part; out.push_back (t); for (auto& w : d.twins) { t.part = w; out.push_back (t); } }
    }
    n = 0;
    for (auto& d : devices) if (tube (d))
    {
        const double k = 1.0 / (double) (1 + d.twins.size());
        for (size_t i = 0; i <= d.twins.size(); ++i) { auto& t = out[n++]; t.plateVolts = d.avgV; t.plateAmps = d.avgI * k; t.screenAmps = d.avgS * k; t.dissipation = d.avgP * k; t.maxDissipation = d.pmax; }
    }
}

} // namespace solder
