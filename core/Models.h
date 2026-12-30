// Device model library. Every parameter can be overridden per component ("tweak" field) .
#pragma once
#include <string>
#include <vector>
#include <map>

namespace solder {

enum class ModelKind { Triode, Pentode, Rectifier, Diode, BJT, JFET, OpAmp };

// Triode  (Koren):   E = Vpk/kp * ln(1+exp(kp*(1/mu + (Vgk+vct)/sqrt(kvb+Vpk^2)))),  Ip = 2*E^ex/kg1
// Pentode (Koren-type, extended with finite plate resistance and plate/screen current division):
//                    E = Vsk/kp * ln(1+exp(kp*(1/mu + Vgk/Vsk)))
//                    Ip = 2*E^ex/kg1 * atan(Vpk/kvb) * (1+lam*Vpk)
//                    Is = 2*E^ex/kg2 * (1 + ks*(1 - 2/pi*atan(Vpk/kvb)))
// Grid current:      Ig = gg * ( ln(1+exp(cg*Vgk))/cg )^xi      (Dempwolf/Zoelzer form)
// Vacuum rectifier:  I  = perv * V^1.5
// Diode:             I  = is*(exp(V/(n*Vt))-1). A zener has bv, its voltage at 5 mA, and nbv, how gradually it starts to conduct
// BJT (Ebers-Moll):  is, bf, br, n         JFET (Shichman-Hodges): beta, vto, lambda. With vto above zero it's a MOSFET
// Op-amp:            gain, gbw, slew, drop (volts lost at each rail), rout. The part itself says what the rails are.
struct DeviceModel
{
    std::string name;
    ModelKind kind = ModelKind::Triode;
    std::string info;
    std::map<std::string, double> p;

    double get (const std::string& k, double fallback = 0.0) const
    {
        auto it = p.find (k);
        return it == p.end() ? fallback : it->second;
    }
};

const std::vector<DeviceModel>& modelLibrary();
const DeviceModel* findModel (const std::string& name, ModelKind kind);
std::vector<std::string> modelNames (ModelKind kind);

/** Applies "mu=95 kg1=1100" style overrides. Returns false (and fills err) on an unknown key or a bad number. */
bool applyTweaks (DeviceModel& m, const std::string& tweaks, std::string& err);

} // namespace solder
