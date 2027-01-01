#include "Engine.h"

using namespace solder;

std::shared_ptr<Runner> Runner::create (const Schematic& drawing, double hostRate, const SimQuality& q, std::vector<Diagnostic>& d, PowerLine line)
{
    const Schematic s = q.guitar ? plugIn (drawing) : drawing.rack ? StereoPair::prepared (drawing) : drawing;
    const int full = AmpEngine::factorFor (q.oversampling, hostRate); int factor = full, reduce = 0;
    for (int i = 0; i < juce::jmin (q.halvings, AmpEngine::maxHalvings (q.oversampling, hostRate)); ++i) { if (factor > 1) factor /= 2; else ++reduce; }
    auto c = SplitCircuit::build (s, q.split, d);
    if (c == nullptr) return nullptr;
    auto r = std::make_shared<Runner>(); r->title = s.title;
    r->factor = factor; r->guitar = q.guitar;
    r->hostRate = hostRate; r->rate = hostRate * factor / (1 << reduce);
    r->fullScale = c->outputFullScale(); r->gain = c->outputGain(); r->stereo = c->stereo() || drawing.rack; const int channels = r->stereo ? 2 : 1;
    c->prepare (r->rate); c->setMains (line.volts); c->setMainsHz (line.hz);
    c->warmUp (8.0);
    if (! c->isStable()) { std::vector<Diagnostic> same; c = SplitCircuit::build (s, false, same); c->prepare (r->rate); c->setMains (line.volts); c->setMainsHz (line.hz); c->warmUp (8.0); }
    if (drawing.rack)
    {
        std::vector<Diagnostic> again; auto t = SplitCircuit::build (s, false, again); t->prepare (r->rate); t->setMains (line.volts); t->setMainsHz (line.hz); t->warmUp (0.01); t->takeOver (*c);
        r->pair.prepare (s, *c, *t, r->rate); r->twin = std::move (t);
    }
    if (c->failedSamples() > 0)
        d.push_back ({ false, "", "The solver struggled to settle this circuit. Check for shorted supplies or missing ground connections." });

    std::vector<int> order;
    for (int i = 0; i < (int) c->controls().size(); ++i) if (! c->controls()[(size_t) i].label.empty()) order.push_back (i);
    std::stable_sort (order.begin(), order.end(), [&] (int a, int b) { return c->controls()[(size_t) a].order < c->controls()[(size_t) b].order; });
    // Controls of the same kind that share a panel name turn together (stereo pots, double-pole switches).
    std::vector<std::pair<int, int>> gang;
    for (size_t i = 0; i < order.size(); ++i)
        for (size_t j = 0; j < i; ++j)
        {
            auto &x = c->controls()[(size_t) order[i]], &y = c->controls()[(size_t) order[j]];
            if (x.label == y.label && x.isSwitch == y.isSwitch) { gang.push_back ({ order[j], order[i] }); order.erase (order.begin() + (std::ptrdiff_t) i--); break; }
        }
    if (order.size() > 16) { order.resize (16); d.push_back ({ false, "", "Only the first 16 named controls appear on the panel." }); }
    for (int i : order) { auto& k = c->controls()[(size_t) i]; r->slots.push_back ({ juce::String::fromUTF8 (k.partName.c_str()), juce::String::fromUTF8 (k.label.c_str()), (float) k.defaultValue, k.isSwitch, i, {} }); for (auto& g : gang) if (g.first == i) r->slots.back().ganged.push_back (g.second); r->smooth[r->slots.size() - 1] = (float) k.defaultValue; }

    int stages = 0; while ((1 << stages) < factor) ++stages;
    if (stages > 0)
    {
        r->os = std::make_unique<juce::dsp::Oversampling<double>> ((size_t) channels, (size_t) stages, juce::dsp::Oversampling<double>::filterHalfBandPolyphaseIIR, true, true);
        r->os->initProcessing (64);
        r->latency = juce::roundToInt (r->os->getLatencyInSamples());
    }
    else if (reduce > 0) { r->reducer = std::make_unique<HalfRate> (reduce, channels); r->latency = HalfRate::latency (reduce); }
    const int same = AmpEngine::latencyFor (q.oversampling, hostRate); r->wait = juce::jlimit (0, 63, same - r->latency); r->latency = same;
    r->buf.setSize (channels, 64); r->buf.clear();
    r->nodeVolts = std::vector<std::atomic<float>> ((size_t) c->numNodes());
    r->nodeTmp.assign ((size_t) c->numNodes(), 0.0);
    r->nodeAcc.assign ((size_t) c->numNodes(), 0.0);
    c->nodeVoltages (r->nodeTmp.data());
    for (size_t i = 0; i < r->nodeTmp.size(); ++i) r->nodeVolts[i].store ((float) r->nodeTmp[i]);
    c->tubeReadings (r->readTmp);
    for (auto& t : r->readTmp) { auto u = std::make_unique<Tube>(); u->part = juce::String::fromUTF8 (t.part.c_str()); if (const int i = s.findPart (t.part); i >= 0) u->model = s.parts[(size_t) i].get ("model"); u->maxWatts = (float) t.maxDissipation; u->volts = (float) t.plateVolts; u->amps = (float) t.plateAmps; u->screen = (float) t.screenAmps; u->watts = (float) t.dissipation; r->tubes.push_back (std::move (u)); }
    r->circuit = std::move (c);
    return r;
}

void Runner::setSlot (size_t i) noexcept { for (auto* c : { circuit.get(), twin.get() }) if (c != nullptr) { c->setControl (slots[i].control, smooth[i]); for (int g : slots[i].ganged) c->setControl (g, smooth[i]); } }

void Runner::snapControls (const std::array<std::atomic<float>, 16>& knobs) noexcept
{
    for (size_t i = 0; i < slots.size(); ++i) { smooth[i] = knobs[i].load(); setSlot (i); }
    circuit->applyControls(); if (twin) twin->applyControls();
}

void Runner::takeOver (Runner& o) noexcept
{
    if (o.slots.size() != slots.size() || o.nodeVolts.size() != nodeVolts.size() || o.tubes.size() != tubes.size()) return;
    smooth = o.smooth; for (size_t i = 0; i < slots.size(); ++i) setSlot (i);
    if (guitar && o.guitar) { pickup.takeOver (o.pickup); pickupVersion = -1; plugged = o.plugged; circuit->setSourceOhms (plugged * pickup.ohms()); }
    circuit->applyControls(); circuit->takeOver (*o.circuit); if (twin && o.twin) { twin->applyControls(); twin->takeOver (o.same ? *o.circuit : *o.twin); same = o.same; alike = o.alike; }
    // Its filters hear what came last, or the circuit would get the note's edge as a kick: a chorus or a reverb repeats that long after the fade
    heard = o.heard; heardPos = o.heardPos;
    for (int done = 0, len = (int) heard.size(); done < len; done += 64)
    {
        auto volt = [&] (int i) { return (double) heard[(size_t) ((heardPos + done + i) % len)]; };
        if (reducer) for (int i = 0; i < 64; ++i) { double y[2] = {}; reducer->tick (volt (i), y, [] (double, double* q) { q[0] = q[1] = 0; }); }
        else if (os) { buf.clear(); for (int i = 0; i < 64; ++i) buf.setSample (0, i, volt (i)); juce::dsp::AudioBlock<double> block (buf.getArrayOfWritePointers(), stereo ? 2 : 1, 64); os->processSamplesUp (block); }
    }
    for (size_t i = 0; i < nodeVolts.size(); ++i) nodeVolts[i].store (o.nodeVolts[i].load (std::memory_order_relaxed), std::memory_order_relaxed);
    for (size_t i = 0; i < tubes.size(); ++i) { auto &t = *tubes[i], &q = *o.tubes[i]; t.volts = q.volts.load(); t.amps = q.amps.load(); t.screen = q.screen.load(); t.watts = q.watts.load(); }
}

void Runner::process (const float* in, float* out, float* right, int n, const std::array<std::atomic<float>, 16>& knobs, double volts, ScopeBuffer* scope, int probe, const GuitarPlug& plug, const std::atomic<int>* knobsFrom, const float* inRight) noexcept
{
    while (n > 0)
    {
        // The knobs are given to another amp while this one still plays, maybe right now: read them first, and then whose they are
        std::array<float, 16> wanted; bool turning = false; for (size_t i = 0; i < slots.size(); ++i) { wanted[i] = knobs[i].load (std::memory_order_acquire); turning = turning || (! slots[i].isSwitch && smooth[i] != wanted[i]); }
        const bool ours = drawing == 0 || knobsFrom == nullptr || drawing >= knobsFrom->load();
        const int m = juce::jmin (n, ours && turning ? 16 : 64); const float maxStep = (float) (m / (hostRate * 0.05));          // full sweep in 50 ms, in small steps: big ones are heard as a rustle
        if (ours) for (size_t i = 0; i < slots.size(); ++i)
        {
            const float target = wanted[i];
            if (smooth[i] == target) continue;
            smooth[i] = slots[i].isSwitch ? target : smooth[i] + juce::jlimit (-maxStep, maxStep, target - smooth[i]);
            setSlot (i);
        }
        if (guitar)
        {
            if (plugged == 0 && plug.here) { pickup.reset(); pickupVersion = -1; }
            plugged = juce::jlimit (0.0, 1.0, plugged + (plug.here ? m : -m) / (hostRate * 0.006)); if (pickupVersion != plug.version) { pickupVersion = plug.version; pickup.set (plug.spec, rate); }
            circuit->setSourceOhms (plugged * pickup.ohms());
        }
        circuit->applyControls(); if (twin) twin->applyControls();
        if (twin)
        {
            // Two channels that carry the same, as from one microphone in the middle, need one circuit. Once they differ the other carries on from where this
            // one is, and it stops again when they have been the same long enough for both circuits to have forgotten that they weren't
            const bool equal = inRight == nullptr || std::memcmp (in, inRight, sizeof (float) * (size_t) m) == 0; alike = equal ? juce::jmin (alike + m, 1 << 30) : 0;
            if (same && ! equal) { twin->takeOver (*circuit); same = false; } else if (! same && alike > hostRate * 10) { same = true; pair.unlink(); }
        }

        for (int i = 0; i < m; ++i) { heard[(size_t) heardPos] = (float) (in[i] * volts); heardPos = (heardPos + 1) % (int) heard.size(); }
        const size_t channels = stereo ? 2 : 1; double* x = buf.getWritePointer (0); double* y = stereo ? buf.getWritePointer (1) : nullptr;
        const double k = 1.0 / fullScale; int steps = 0;
        double other = 0;                                                    // the right channel's voltage, for studio gear
        auto step = [&] (double volt, double* o)
        {
            if (twin && ! same) pair.link();
            if (plugged > 0)
            {
                // The circuit and the guitar in one step: the guitar's resistance is part of the circuit's matrix, and what the circuit draws goes back into the guitar
                const double usual = volt / pickupLoad, e = volt + plugged * (pickup.open (0) + pickup.ohms() * usual);
                o[0] = circuit->process (e) * k; const double amps = circuit->inputAmps (e); pickup.close (juce::jlimit (-0.1, 0.1, std::isfinite (amps) ? amps : 0.0) - usual);
            }
            else o[0] = circuit->process (volt) * k;
            if (twin) { o[1] = same ? o[0] : twin->process (other) * k; if (! same && std::abs (o[0] - o[1]) > 1e-4) alike = 0; } else if (stereo) o[1] = circuit->right() * k;
            if (scope != nullptr && probe > 0 && steps++ % factor == 0) for (int q = juce::roundToInt (hostRate * factor / rate); --q >= 0;) scope->push ((float) circuit->probe (probe));       // the scope runs at the host's rate
            if (++tapCount >= 41)                                            // node meters: averaged over about 0.35 s
            {
                tapCount = 0;
                circuit->nodeVoltages (nodeTmp.data());
                for (size_t q = 0; q < nodeTmp.size(); ++q) nodeAcc[q] += nodeTmp[q];
                if (++tapAcc >= (int) (rate * 0.35 / 41))
                {
                    for (size_t q = 0; q < nodeAcc.size(); ++q) { nodeVolts[q].store ((float) (nodeAcc[q] / tapAcc), std::memory_order_relaxed); nodeAcc[q] = 0; }
                    tapAcc = 0;
                    circuit->tubeReadings (readTmp);                         // vector already sized: no allocation
                    for (size_t q = 0; q < tubes.size(); ++q) { auto& t = *tubes[q]; auto& s = readTmp[q]; t.volts = (float) s.plateVolts; t.amps = (float) s.plateAmps; t.screen = (float) s.screenAmps; t.watts = (float) s.dissipation; }
                    failures.store ((int) circuit->failedSamples(), std::memory_order_relaxed);
                }
            }
        };
        if (reducer) for (int i = 0; i < m; ++i) { double o[2] = {}; reducer->tick ((double) in[i] * volts, o, step); x[i] = o[0]; if (stereo) y[i] = o[1]; }
        else
        {
            for (int i = 0; i < m; ++i) x[i] = (double) in[i] * volts;
            if (twin && inRight != nullptr) for (int i = 0; i < m; ++i) y[i] = (double) inRight[i] * volts; else if (stereo) juce::FloatVectorOperations::clear (y, m);          // an amp's second channel only carries the way back down
            juce::dsp::AudioBlock<double> block (buf.getArrayOfWritePointers(), channels, (size_t) m), up (block);
            if (os) up = os->processSamplesUp (block);
            double* u = up.getChannelPointer (0); double* w = stereo ? up.getChannelPointer (1) : nullptr;
            for (int i = 0, N = (int) up.getNumSamples(); i < N; ++i) { double o[2]; if (twin) other = w[i]; step (u[i], o); u[i] = o[0]; if (w != nullptr) w[i] = o[1]; }
            if (os) os->processSamplesDown (block);
        }
        if (stereo && right == nullptr) for (int i = 0; i < m; ++i) out[i] = (float) (0.5 * (x[i] + y[i]));
        else for (int i = 0; i < m; ++i) out[i] = (float) x[i];
        if (right != nullptr) { for (int i = 0; i < m; ++i) right[i] = stereo ? (float) y[i] : out[i]; right += m; }
        if (wait > 0) for (int i = 0; i < m; ++i)
        {
            const auto at = (size_t) pastPos, from = (size_t) ((pastPos - wait) & 63); pastPos = (pastPos + 1) & 63;
            past[0][at] = out[i]; past[1][at] = right != nullptr ? right[i - m] : out[i];
            out[i] = past[0][from]; if (right != nullptr) right[i - m] = past[1][from];
        }
        if (twin) reduction.store ((float) pair.reduction(), std::memory_order_relaxed);
        in += m; out += m; n -= m; if (inRight != nullptr) inRight += m;
    }
}

// ---------------------------------------------------------------------------------------------------
AmpEngine::AmpEngine() : juce::Thread ("Solder circuit builder") { startThread (juce::Thread::Priority::normal); }
AmpEngine::~AmpEngine()
{
    cancelPendingUpdate();
    signalThreadShouldExit(); notify(); stopThread (10000);
}

int AmpEngine::factorFor (int choice, double hostRate)
{
    if (choice == 1) return 2;
    if (choice == 2) return 4;
    if (choice == 3) return 8;
    if (choice == SimQuality::hostRate) return 1;
    int f = 1; while (hostRate * f < 88000.0 && f < 8) f *= 2;
    return f;
}

int AmpEngine::maxHalvings (int choice, double hostRate)
{
    if (choice == SimQuality::hostRate) return 0;
    const double top = hostRate * factorFor (choice, hostRate); int n = 0; while (top / (2 << n) >= 44000 && top / (2 << n) * (1 << HalfRate::maxStages) >= hostRate) ++n;
    return n;
}

int AmpEngine::latencyFor (int choice, double hostRate)
{
    static const auto up = [] { std::array<int, 4> l {}; for (size_t i = 1; i < l.size(); ++i) { juce::dsp::Oversampling<double> os (1, i, juce::dsp::Oversampling<double>::filterHalfBandPolyphaseIIR, true, true); os.initProcessing (64); l[i] = juce::roundToInt (os.getLatencyInSamples()); } return l; }();
    static const std::array<int, HalfRate::maxStages + 1> down { 0, HalfRate::latency (1), HalfRate::latency (2) };
    int top = 0; while ((1 << top) < factorFor (choice, hostRate)) ++top;
    int most = 0; for (int h = 0; h <= maxHalvings (choice, hostRate); ++h) most = juce::jmax (most, top >= h ? up[(size_t) (top - h)] : down[(size_t) (h - top)]);
    return most;
}

void AmpEngine::setSchematic (const Schematic& s)
{
    const juce::ScopedLock sl (lock);
    drawn = s; schematic = solder::applyUnit (withCabinet (s));      // the engine plays this particular unit; the editor keeps showing the drawing
    ++drawing; request();
}

void AmpEngine::setCabinet (const CabinetSpec& c)
{
    const juce::ScopedLock sl (lock); if (hasCabinet && c == cabinet) return; cabinet = c; hasCabinet = true;
    if (std::none_of (drawn.parts.begin(), drawn.parts.end(), [] (const Part& p) { return p.type == PartType::Speaker && p.get ("load") == "cabinet page"; })) return;
    schematic = solder::applyUnit (withCabinet (drawn)); ++load; request();        // the same drawing number: the new version carries on from the old one's voltages
}

void AmpEngine::request()
{
    const juce::ScopedLock sl (lock);
    if (hostRate <= 0) return;
    pending = { schematic, hostRate, wanted, ++requestId, drawing, load, circuit };
    hasPending = true; building = true;
    notify();
}

void AmpEngine::setQuality (const SimQuality& q)
{
    const juce::ScopedLock sl (lock);
    if (q == wanted) return;
    const bool onlySplit = q.oversampling == wanted.oversampling && q.halvings == wanted.halvings && q.guitar == wanted.guitar; wanted = q;
    if (! onlySplit || solder::canSplit (schematic)) request();
}

void AmpEngine::prepare (double rate, int block, const SimQuality& q)
{
    Schematic s, spare; int number = 0, box = 0, which = 0;
    {
        const juce::ScopedLock sl (lock);
        fadeBuf.assign ((size_t) juce::jmax (block, 64), 0.0f); fadeRight = fadeBuf;
        longFade = (int) (rate * 0.02);
        const bool same = rate == hostRate && q == wanted && cur != nullptr && block <= maxBlock && ! building.load();
        wanted = q; hostRate = rate; maxBlock = block;
        if (same) return;
        s = schematic; spare = good; number = drawing; box = load; which = circuit;
        hasPending = false; ++requestId;
    }
    std::vector<Diagnostic> d;
    auto r = Runner::create (s, rate, q, d, line());
    if (r == nullptr && ! spare.parts.empty()) { std::vector<Diagnostic> ignored; s = spare; number = 0; r = Runner::create (s, rate, q, ignored, line()); }       // the last working version, at the new rate
    if (r != nullptr) { r->drawing = number; r->load = box; r->which = which; r->snapControls (knobs); }
    const juce::ScopedLock sl (lock); if (r != nullptr) good = s;
    finished = { r, d, requestId.load() }; hasFinished = true;
    if (r != nullptr)
    {
        // The host isn't processing while it prepares us, so go live without a fade.
        for (auto* old : { next.exchange (nullptr), cur, prev, incoming }) if (old != nullptr) old->stage = Runner::retired;
        cur = r.get(); prev = incoming = nullptr; swap = noSwap; r->stage = Runner::live;
        alive.push_back (r);
        finished.r->stage = Runner::live;
    }
    building = false;
    triggerAsyncUpdate();
}

void AmpEngine::run()
{
    while (! threadShouldExit())
    {
        Request rq; bool have = false;
        { const juce::ScopedLock sl (lock); if (hasPending) { rq = pending; hasPending = false; have = true; } }
        if (! have) { wait (-1); continue; }
        std::vector<Diagnostic> d;
        auto r = Runner::create (rq.s, rq.rate, rq.quality, d, line()); if (r != nullptr) { r->drawing = rq.drawing; r->load = rq.load; r->which = rq.circuit; }
        const juce::ScopedLock sl (lock);
        if (rq.id != requestId.load()) continue;           // something newer is on its way
        if (r != nullptr) good = rq.s;
        finished = { r, std::move (d), rq.id }; hasFinished = true; building = false;
        triggerAsyncUpdate();
    }
}

void AmpEngine::handleAsyncUpdate()
{
    Result res;
    { const juce::ScopedLock sl (lock); if (! hasFinished) return; res = std::move (finished); hasFinished = false; }
    diags = std::move (res.d);
    if (res.r != nullptr)
    {
        if (onNewRunner) onNewRunner (*res.r);
        if (res.r->stage.load() == Runner::queued) { res.r->snapControls (knobs); publish (res.r); }
        shown = res.r;
    }
    if (onBuildFinished) onBuildFinished();
    collect();
}

void AmpEngine::publish (std::shared_ptr<Runner> r)
{
    { const juce::ScopedLock sl (lock); alive.push_back (r); }
    if (auto* skipped = next.exchange (r.get())) skipped->stage = Runner::retired;
}

void AmpEngine::collect()
{
    const juce::ScopedLock sl (lock);
    alive.erase (std::remove_if (alive.begin(), alive.end(), [] (auto& p) { return p->stage.load() == Runner::retired; }), alive.end());
}

bool AmpEngine::process (const float* in, float* out, int n, double volts, float* right, const float* inRight) noexcept
{
    const auto t0 = juce::Time::getHighResolutionTicks();
    const int total = n;
    if (prev == nullptr && swap == noSwap)
        if (auto* nx = next.exchange (nullptr)) 
        {
            nx->stage = Runner::live;
            if (cur != nullptr && nx->which == cur->which)
            {
                prev = cur; fadePos = settle = 0; fadeLen = longFade;
                if (nx->drawing != 0 && nx->drawing == cur->drawing)
                {
                    // Another cabinet takes the long fade: a different box pushes back differently, and the cone needs a moment to settle in it. Otherwise only
                    // the quality changes: carry on from the same voltages. The two then differ so little that a very short fade will do. It has to
                    // be short, because both run during it: within a quarter of the block, that costs less than going on with a heavier version would.
                    nx->takeOver (*cur); if (nx->load == cur->load) fadeLen = juce::jlimit (juce::jmax (32, longFade / 30), juce::jmax (32, longFade / 7), juce::jmax (n, whole) / 4); settle = fadeLen / 2;        // settle: its filters start empty
                }
                cur = nx;
            }
            else { swapPos = 0; if (cur != nullptr) { swap = goingOut; incoming = nx; } else { swap = listening; cur = nx; } }
        }
    if (cur == nullptr) { juce::FloatVectorOperations::clear (out, n); if (right != nullptr) juce::FloatVectorOperations::clear (right, n); return false; }

    cur->setLine (line()); if (prev != nullptr) prev->setLine (line()); if (incoming != nullptr) incoming->setLine (line());
    const int probe = probeNode.load (std::memory_order_relaxed);
    const int outLen = juce::jmax (1, (int) (hostRate * outSeconds)), listenLen = (int) (hostRate * listenSeconds), inLen = listenLen + juce::jmax (1, (int) (hostRate * inSeconds));
    // One signal or two: between amps that differ in that, the change comes while nothing is heard
    if (swap == noSwap) wide = cur->isStereo() || (prev != nullptr && prev->isStereo());
    else if (const auto* nx = incoming != nullptr ? incoming : cur; (incoming != nullptr ? outLen : 0) + listenLen - swapPos < n) wide = wide || nx->isStereo();
    const bool two = right != nullptr && wide;
    while (n > 0)
    {
        const int node = probe > 0 && probe < (int) cur->nodeVolts.size() ? probe : 0;
        if (swap != noSwap)
        {
            const int end = swap == goingOut ? outLen : inLen, m = juce::jmin (n, end - swapPos, (int) fadeBuf.size()); const float *x = in, *y = inRight;
            if (const int soft = listenLen / 3; swap == listening && swapPos < soft)        // it gets to hear the note gradually. All at once would be a click, which a spring or a tape echo gives back long after it has faded in
            {
                for (int i = 0; i < m; ++i) { const float t = juce::jmin (1.0f, (float) (swapPos + i) / (float) soft), k = t * t * (3 - 2 * t); fadeBuf[(size_t) i] = in[i] * k; if (inRight != nullptr) fadeRight[(size_t) i] = inRight[i] * k; } x = fadeBuf.data(); if (inRight != nullptr) y = fadeRight.data();
            }
            cur->process (x, out, right, m, knobs, volts, &scope, node, plug, &knobsFrom, y);
            for (int i = 0; i < m; ++i, ++swapPos) { const float g = swap == goingOut ? 1 - (float) (swapPos + 1) / (float) outLen : juce::jmax (0.0f, (float) (swapPos - listenLen) / (float) (inLen - listenLen)); out[i] *= g; if (right != nullptr) right[i] *= g; }
            if (swapPos >= end) { swapPos = 0; if (swap == goingOut) { cur->stage = Runner::retired; cur = std::exchange (incoming, nullptr); swap = listening; } else swap = noSwap; }
            in += m; out += m; n -= m; if (right != nullptr) right += m; if (inRight != nullptr) inRight += m; continue;
        }
        const int m = juce::jmin (n, (int) fadeBuf.size(), prev != nullptr ? juce::jmax (1, fadeLen - fadePos) : n);
        if (prev != nullptr)
        {
            prev->process (in, fadeBuf.data(), right != nullptr ? fadeRight.data() : nullptr, m, knobs, volts, nullptr, 0, plug, &knobsFrom, inRight);
            cur->process (in, out, right, m, knobs, volts, &scope, node, plug, &knobsFrom, inRight);
            for (int i = 0; i < m; ++i)
            {
                const float g = juce::jlimit (0.0f, 1.0f, (float) (fadePos - settle) / (float) (fadeLen - settle));
                out[i] = out[i] * g + fadeBuf[(size_t) i] * (1 - g); if (right != nullptr) right[i] = right[i] * g + fadeRight[(size_t) i] * (1 - g);
                ++fadePos;
            }
            if (fadePos >= fadeLen) { prev->stage = Runner::retired; prev = nullptr; }
        }
        else cur->process (in, out, right, m, knobs, volts, &scope, node, plug, &knobsFrom, inRight);
        in += m; out += m; n -= m; if (right != nullptr) right += m; if (inRight != nullptr) inRight += m;
    }
    const double el = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    const float load = (float) (el * hostRate / juce::jmax (1, total));
    const float part = 1 - std::exp (-(float) total / (float) (hostRate * 0.1)); cpuLoad.store (cpuLoad.load (std::memory_order_relaxed) * (1 - part) + part * load, std::memory_order_relaxed); return two;
}
