#include "Engine.h"

using namespace solder;

std::shared_ptr<Runner> Runner::create (const Schematic& s, double hostRate, int factor, bool split, int maxBlock, std::vector<Diagnostic>& d)
{
    auto c = SplitCircuit::build (s, split, d);
    if (c == nullptr) return nullptr;
    auto r = std::make_shared<Runner>();
    r->factor = factor;
    r->rate = hostRate * factor;
    r->fullScale = c->outputFullScale();
    c->prepare (r->rate);
    c->warmUp (8.0);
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
        r->os = std::make_unique<juce::dsp::Oversampling<double>> (1, (size_t) stages, juce::dsp::Oversampling<double>::filterHalfBandPolyphaseIIR, true, true);
        r->os->initProcessing (64);
        r->latency = juce::roundToInt (r->os->getLatencyInSamples());
    }
    juce::ignoreUnused (maxBlock);
    r->buf.setSize (1, 64);
    r->nodeVolts = std::vector<std::atomic<float>> ((size_t) c->numNodes());
    r->nodeTmp.assign ((size_t) c->numNodes(), 0.0);
    r->nodeAcc.assign ((size_t) c->numNodes(), 0.0);
    c->nodeVoltages (r->nodeTmp.data());
    for (size_t i = 0; i < r->nodeTmp.size(); ++i) r->nodeVolts[i].store ((float) r->nodeTmp[i]);
    c->tubeReadings (r->readTmp);
    for (auto& t : r->readTmp) { auto u = std::make_unique<Tube>(); u->part = juce::String::fromUTF8 (t.part.c_str()); u->maxWatts = (float) t.maxDissipation; u->volts = (float) t.plateVolts; u->amps = (float) t.plateAmps; u->screen = (float) t.screenAmps; u->watts = (float) t.dissipation; r->tubes.push_back (std::move (u)); }
    r->circuit = std::move (c);
    return r;
}

void Runner::setSlot (size_t i) noexcept { circuit->setControl (slots[i].control, smooth[i]); for (int g : slots[i].ganged) circuit->setControl (g, smooth[i]); }

void Runner::snapControls (const std::array<std::atomic<float>, 16>& knobs) noexcept
{
    for (size_t i = 0; i < slots.size(); ++i) { smooth[i] = knobs[i].load(); setSlot (i); }
    circuit->applyControls();
}

void Runner::process (const float* in, float* out, int n, const std::array<std::atomic<float>, 16>& knobs, double volts, ScopeBuffer* scope, int probe) noexcept
{
    const float maxStep = (float) (64.0 * factor / (rate * 0.05));          // full sweep in 50 ms
    while (n > 0)
    {
        const int m = juce::jmin (n, 64);
        for (size_t i = 0; i < slots.size(); ++i)
        {
            const float target = knobs[i].load (std::memory_order_relaxed);
            if (smooth[i] == target) continue;
            smooth[i] = slots[i].isSwitch ? target : smooth[i] + juce::jlimit (-maxStep, maxStep, target - smooth[i]);
            setSlot (i);
        }
        circuit->applyControls();

        double* x = buf.getWritePointer (0);
        for (int i = 0; i < m; ++i) x[i] = (double) in[i] * volts;
        juce::dsp::AudioBlock<double> block (&x, 1, (size_t) m), up (block);
        if (os) up = os->processSamplesUp (block);
        double* u = up.getChannelPointer (0);
        const int N = (int) up.getNumSamples();
        const double k = 1.0 / fullScale;
        for (int i = 0; i < N; ++i)
        {
            u[i] = circuit->process (u[i]) * k;
            if (scope != nullptr && probe > 0 && i % factor == 0) scope->push ((float) circuit->probe (probe));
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
        }
        if (os) os->processSamplesDown (block);
        for (int i = 0; i < m; ++i) out[i] = (float) x[i];
        in += m; out += m; n -= m;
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
    int f = 1; while (hostRate * f < 88000.0 && f < 8) f *= 2;
    return f;
}

void AmpEngine::setSchematic (const Schematic& s)
{
    const juce::ScopedLock sl (lock);
    schematic = solder::applyUnit (s);      // the engine plays this particular unit; the editor keeps showing the drawing
    if (hostRate <= 0) return;
    pending = { schematic, hostRate, factorFor (osChoice, hostRate), maxBlock, ++requestId, split };
    hasPending = true; building = true;
    notify();
}

void AmpEngine::setOversampling (int choice)
{
    if (choice == osChoice) return;
    osChoice = choice;
    if (hostRate > 0) setSchematic (Schematic (schematic));
}

void AmpEngine::setSplit (bool on)
{
    const juce::ScopedLock sl (lock);
    if (on == split) return;
    split = on;
    if (hostRate > 0 && solder::canSplit (schematic)) setSchematic (Schematic (schematic));
}

void AmpEngine::prepare (double rate, int block, int choice)
{
    Schematic s, spare; bool two = false;
    {
        const juce::ScopedLock sl (lock);
        fadeBuf.assign ((size_t) juce::jmax (block, 64), 0.0f);
        fadeLen = (int) (rate * 0.02);
        const bool same = rate == hostRate && choice == osChoice && cur != nullptr && block <= maxBlock && ! building.load();
        osChoice = choice; hostRate = rate; maxBlock = block;
        if (same) return;
        s = schematic; spare = good; two = split;
        hasPending = false; ++requestId;
    }
    std::vector<Diagnostic> d;
    auto r = Runner::create (s, rate, factorFor (choice, rate), two, block, d);
    if (r == nullptr && ! spare.parts.empty()) { std::vector<Diagnostic> ignored; s = spare; r = Runner::create (s, rate, factorFor (choice, rate), two, block, ignored); }       // the last working version, at the new rate
    if (r != nullptr) r->snapControls (knobs);
    const juce::ScopedLock sl (lock); if (r != nullptr) good = s;
    finished = { r, d, requestId.load() }; hasFinished = true;
    if (r != nullptr)
    {
        // The host isn't processing while it prepares us, so go live without a fade.
        for (auto* old : { next.exchange (nullptr), cur, prev }) if (old != nullptr) old->stage = Runner::retired;
        cur = r.get(); prev = nullptr; r->stage = Runner::live;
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
        auto r = Runner::create (rq.s, rq.rate, rq.factor, rq.split, rq.block, d);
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

void AmpEngine::process (const float* in, float* out, int n, double volts) noexcept
{
    const auto t0 = juce::Time::getHighResolutionTicks();
    const int total = n;
    if (prev == nullptr)
        if (auto* nx = next.exchange (nullptr)) { nx->stage = Runner::live; if (cur != nullptr) { prev = cur; fadePos = 0; } cur = nx; }
    if (cur == nullptr) { juce::FloatVectorOperations::clear (out, n); return; }

    const int probe = probeNode.load (std::memory_order_relaxed);
    const int node = probe > 0 && probe < (int) cur->nodeVolts.size() ? probe : 0;
    while (n > 0)
    {
        const int m = juce::jmin (n, (int) fadeBuf.size());
        if (prev != nullptr)
        {
            prev->process (in, fadeBuf.data(), m, knobs, volts, nullptr, 0);
            cur->process (in, out, m, knobs, volts, &scope, node);
            for (int i = 0; i < m; ++i)
            {
                const float g = juce::jmin (1.0f, (float) fadePos / (float) fadeLen);
                out[i] = out[i] * g + fadeBuf[(size_t) i] * (1 - g);
                ++fadePos;
            }
            if (fadePos >= fadeLen) { prev->stage = Runner::retired; prev = nullptr; }
        }
        else cur->process (in, out, m, knobs, volts, &scope, node);
        in += m; out += m; n -= m;
    }
    const double el = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    const float load = (float) (el * hostRate / juce::jmax (1, total));
    cpuLoad.store (cpuLoad.load (std::memory_order_relaxed) * 0.95f + 0.05f * load, std::memory_order_relaxed);
}
