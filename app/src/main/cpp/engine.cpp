// TinyStudio - engine implementation
#include "engine.h"
#include <cstring>


Engine::Engine(float sampleRate) : sr(sampleRate) {
    for (int t = 0; t < kTracks; ++t) {
        Track &tr = tracks[t];
        for (int i = 0; i < kTrackParams; ++i) tr.base[i] = tr.active[i] = 0.5f;
        tr.base[TP_LEVEL] = tr.active[TP_LEVEL] = 0.75f;
        tr.base[TP_DLY] = tr.active[TP_DLY] = 0.f;
        tr.base[TP_REV] = tr.active[TP_REV] = 0.f;
        for (int k = 0; k < kModSlots; ++k) tr.base[TP_MOD_AMT0 + k] = tr.active[TP_MOD_AMT0 + k] = 0.5f;
        tr.base[TP_MENV_A] = tr.active[TP_MENV_A] = 0.f;
        tr.base[TP_MENV_D] = tr.active[TP_MENV_D] = 0.4f;
        std::memset(tr.matMod, 0, sizeof(tr.matMod));
        tr.machineId = t < 6 ? t : M_SYNTH;
        tr.mach = makeMachine(tr.machineId, sr, &tr.slot);
        gTrkL[t] = gTrkR[t] = 1.f; gTrkD[t] = gTrkV[t] = 0.f;
        route[t].store(0);
        trackDensity[t].store(0.5f);
    }
    for (float &m : master) m = 0.5f;
    master[MP_DLEVEL] = 0.6f; master[MP_RLEVEL] = 0.6f; master[MP_DRIVE] = 0.f; master[MP_VOLUME] = 0.8f;
    master[MP_CAMT] = 0.5f; master[MP_CSPEED] = 0.4f; master[MP_CKEY] = 0.f; master[MP_CMIX] = 0.f;
    // send effects: TapeDelay2 on A (track Dly sends), Galactic on B (track Rev sends), fully wet
    {
        const int a = awfx::find("TapeDelay2"), b = awfx::find("Galactic");
        sendFx[0].setType(a); sendFx[1].setType(b);
        for (int k = 0; k < kInsertControls; ++k) {
            master[kSendParams[0][k]] = k < awfx::numParams(a) ? awfx::paramDefault(a, k) : 0.5f;
            master[kSendParams[1][k]] = k < awfx::numParams(b) ? awfx::paramDefault(b, k) : 0.5f;
        }
        master[kSendParams[0][0]] = 0.45f; master[kSendParams[0][1]] = 0.4f; master[kSendParams[0][4]] = 0.2f;   // time, regen, flutter
        master[kSendParams[1][3]] = 0.7f;                                                                           // bigness
    }
    for (auto &f : fxOn) f.store(false);
    for (auto &v : lfoVal) v.store(0.f);
    std::memset(trackMod, 0, sizeof(trackMod)); std::memset(masterMod, 0, sizeof(masterMod));
    for (int i = 0; i < kMasterParams; ++i) mEff[i] = master[i];
    for (auto &tr : tracks) std::memcpy(tr.eff, tr.active, sizeof(tr.eff));
    setSampleRate(sr);
}

Engine::~Engine() {
    for (auto &tr : tracks) { delete tr.mach; delete tr.slot.sample; }
    freeRetired();
}

void Engine::setSampleRate(float s) {
    sr = s;
    for (auto &tr : tracks) if (tr.mach) tr.mach->sr = sr;
    for (auto &f : sendFx) f.prepare(sr);
    for (auto &tr : tracks) { tr.ins[0].prepare(sr); tr.ins[1].prepare(sr); }
    for (auto &m : mfx) m.prepare(sr);
    dcL.setLP(8.f, sr); dcR.setLP(8.f, sr);
    pbL.assign((int)(sr * 4.f), 0.f); pbR.assign((int)(sr * 4.f), 0.f); pw = 0;
    wowL.assign(4096, 0.f); wowR.assign(4096, 0.f); ww = 0;
    lofiL.setLP(3500.f, sr); lofiR.setLP(3500.f, sr);
    kLoL.set(250.f, 0.6f, sr); kLoR.set(250.f, 0.6f, sr); kHiL.set(2500.f, 0.6f, sr); kHiR.set(2500.f, 0.6f, sr);
    flL.assign(2048, 0.f); flR.assign(2048, 0.f); flW = 0;
    distL.setLP(7000.f, sr); distR.setLP(7000.f, sr);
}

void Engine::freeRetired() {
    Retired r;
    while (retired.pop(r)) {
        if (r.kind == 0) delete (Machine *)r.ptr;
        else delete (Sample *)r.ptr;
    }
}

void Engine::handleCmd(const Cmd &c) {
    switch (c.type) {
        case C_PLAY: {
            songPos = 0; patStart = 0; lastBoundary = -1; lastClickBeat = -1;
            for (auto &tr : tracks) tr.skipK.store(-1);
            if (songMode.load() && songLen.load() > 0) {
                int r = std::clamp(songStart.load(), 0, songLen.load() - 1);
                songRow.store(r); songRepeat.store(0);
                curPattern.store(std::clamp((int)songPat[r], 0, kPatterns - 1));
                queuedPattern.store(curPattern.load());
            } else curPattern.store(queuedPattern.load());
            for (auto &tr : tracks) { tr.nextK = 0; tr.pre = true; tr.ratchLeft = 0; }
            playing.store(true);
            break;
        }
        case C_STOP: stopNow(); break;
        case C_NOTE_ON: {
            if (c.a < 0 || c.a >= kTracks) break;
            Track &tr = tracks[c.a];
            TrigParams tp;
            std::memcpy(tp.p, tr.base, sizeof(tp.p));
            tp.vel = c.v; tp.note = c.b; tp.chord = 0; tp.gateSamples = -1.f;
            tp.notes[0] = c.b; tp.nnotes = 1;
            if (tr.arpCfg.on.load(std::memory_order_relaxed)) {
                // live arp: held keys are the notes; HOLD latches them until a fresh set is played
                arp::State &A = tr.arp;
                if (!A.running || !A.live || (A.nheld == 0 && A.latchedRelease)) { A.nin = 0; A.nheld = 0; A.latchedRelease = false; }
                if (A.nheld < arp::State::kMaxIn) A.held[A.nheld++] = c.b;
                bool have = false; for (int k = 0; k < A.nin; ++k) have |= A.in[k] == c.b;
                if (!have && A.nin < arp::State::kMaxIn) A.in[A.nin++] = c.b;
                arp::build(A, tr.arpCfg);
                if (!A.running || !A.live) arp::start(A, tr.arpCfg, tp, 0, -1, true, sr, bpm.load());
                else A.tp = tp, A.tp.nnotes = 1;
                break;
            }
            emit(c.a, tp, 0);
            break;
        }
        case C_NOTE_OFF: {
            if (c.a < 0 || c.a >= kTracks || nev >= kMaxEv) break;
            Ev &e = evs[nev++]; e.track = c.a; e.offset = 0; e.tp.note = c.b; e.tp.vel = -1.f; // vel<0 marks note-off
            arp::State &A = tracks[c.a].arp;
            if (A.live) {
                int w = 0; for (int k = 0; k < A.nheld; ++k) if (A.held[k] != c.b) A.held[w++] = A.held[k];
                A.nheld = w;
                if (tracks[c.a].arpCfg.hold.load(std::memory_order_relaxed)) { if (A.nheld == 0) A.latchedRelease = true; }
                else {
                    w = 0; for (int k = 0; k < A.nin; ++k) if (A.in[k] != c.b) A.in[w++] = A.in[k];
                    A.nin = w;
                    if (A.nin == 0) A.running = false; else arp::build(A, tracks[c.a].arpCfg);
                }
            }
            break;
        }
        case C_SET_MACHINE: {
            Track &tr = tracks[c.a];
            Machine *old = tr.mach;
            tr.mach = (Machine *)c.ptr; tr.machineId = c.b;
            if (old) retired.push({0, old});
            break;
        }
        case C_SET_SAMPLE: {
            Track &tr = tracks[c.a];
            if (tr.mach) tr.mach->allOff();
            Sample *old = tr.slot.sample;
            tr.slot.sample = (Sample *)c.ptr;
            if (old) retired.push({1, old});
            break;
        }
        case C_PANIC:
            for (auto &tr : tracks) { tr.arp.running = false; tr.arp.nheld = 0; if (tr.mach) tr.mach->allOff(); }
            break;
        case C_SURGE_PATCH:
#ifdef TS_WITH_SURGE
            if (c.a >= 0 && c.a < kTracks && tracks[c.a].mach && tracks[c.a].mach->isSurge())
                surgeQueuePatch(tracks[c.a].mach, c.b);
#endif
            break;
    }
}

void Engine::snapshotClock(long long frame) {
    clkSeq.fetch_add(1, std::memory_order_acq_rel);   // odd = being written
    clkFrame = frame; clkSongPos = songPos; clkPatStart = (double)patStart;
    clkStepsPerFrame = bpm.load() / 60.0 * 4.0 / sr;
    clkPlaying = playing.load(std::memory_order_relaxed);
    clkSeq.fetch_add(1, std::memory_order_acq_rel);
}

void Engine::stopNow() {
    playing.store(false);
    for (auto &tr : tracks) { tr.ratchLeft = 0; tr.curStep.store(-1); if (!tr.arp.live) tr.arp.running = false; if (tr.mach) tr.mach->allOff(); }
}

void Engine::emit(int t, const TrigParams &tp, int offset, int kind) {
    if (nev >= kMaxEv) return;
    Ev &e = evs[nev++]; e.track = t; e.offset = offset; e.tp = tp; e.kind = kind;
}

bool Engine::evalCond(Track &tr, const Step &s, int loop) {
    const int t = (int)(&tr - tracks);
    return condPasses(t, s.prob, s.cond, loop, tr.pre, t > 0 ? tracks[t - 1].pre : tr.pre);
}

/** chance + trig condition; pre is the PRE flag this kind of roll reads and updates */
bool Engine::condPasses(int t, int prob, int c, int loop, bool &pre, bool neighbourPre) {
    bool probOk = prob >= 100 || seqRng.uni() * 100.f < (float)scaledProb(prob, t);
    bool condOk = true, updatesPre = true;
    switch (c) {
        case 0: updatesPre = prob < 100; break;
        case 1: condOk = fill.load(); break;
        case 2: condOk = !fill.load(); break;
        case 3: condOk = pre; updatesPre = false; break;
        case 4: condOk = !pre; updatesPre = false; break;
        case 5: condOk = neighbourPre; updatesPre = false; break;
        case 6: condOk = !neighbourPre; updatesPre = false; break;
        case 7: condOk = loop == 0; break;
        case 8: condOk = loop != 0; break;
        default: {
            int idx = c - kCondFixed, a = 1, b = 2;
            for (b = 2; b <= 8; ++b) { if (idx < b) { a = idx + 1; break; } idx -= b; }
            if (b > 8) { b = 8; a = 8; }
            condOk = (loop % b) == (a - 1);
        }
    }
    bool res = probOk && condOk;
    if (updatesPre) pre = res;
    return res;
}

void Engine::fireStep(int t, long long k, int offset, int mult) {
    Track &tr = tracks[t];
    const Pattern &P = patterns[curPattern.load(std::memory_order_relaxed)];
    int len = std::clamp((int)P.length[t], 1, kMaxSteps);
    long long rel = k;
    int idx = (int)(rel % len);
    int loop = (int)(rel / len);
    tr.curStep.store(idx, std::memory_order_relaxed);
    const Step &s = P.steps[t][idx];
    if (!s.on) return;
    if (tr.skipK.load(std::memory_order_relaxed) == k) { tr.skipK.store(-1, std::memory_order_relaxed); return; }
    const bool lockOnly = (s.lflags & 2) != 0;
    seedStep(t, k, mult, 0);
    if (!lockOnly && !evalCond(tr, s, loop)) return;
    if (tr.mute.load(std::memory_order_relaxed) && !lockOnly) return;
    const float sps = sr * 60.f / (bpm.load() * 4.f) / mult;   // samples per step of this track
    TrigParams tp;
    // the step's locks have their own chance + condition: if they fail, the step plays with the track's normal sound
    const bool separate = (s.lflags & 1) != 0;
    const bool lockCond = condPasses(t, separate ? 100 : s.lprob, s.lcond, loop, tr.lpre, t > 0 ? tracks[t - 1].lpre : tr.lpre);
    for (int i = 0; i < kTrackParams; ++i) {
        const bool use = s.lock[i] >= 0.f && lockCond && (!separate || s.lprob >= 100 || seqRng.uni() * 100.f < (float)scaledProb(s.lprob, t));
        tp.p[i] = use ? s.lock[i] : tr.base[i];
    }
    if (lockOnly) {   // just move the sound; the next normal step resets it
        tp.vel = 0.f; tp.note = s.note; tp.nnotes = 0;
        emit(t, tp, offset, 1);
        return;
    }
    tp.vel = s.vel / 127.f; tp.note = s.note; tp.chord = s.chord;
    tp.rnd = seqRng.next();
    if (s.vrand) tp.vel = clampf(tp.vel + seqRng.next() * s.vrand / 127.f, 1.f / 127.f, 1.f);
    tp.notes[0] = s.note; tp.nnotes = 1;
    for (int k = 0; k < 3; ++k) if (s.extra[k] >= 0) tp.notes[tp.nnotes++] = s.extra[k];
    if (s.nrand) {
        const int d = (int)std::lround(seqRng.next() * s.nrand);
        for (int k = 0; k < tp.nnotes; ++k) tp.notes[k] = std::clamp(tp.notes[k] + d, 0, 127);
        tp.note = tp.notes[0];
    }
    tp.gateSamples = std::max(1.f, s.len * sps);
    if (tr.arpCfg.on.load(std::memory_order_relaxed) && !(tr.arp.live && tr.arp.running)) {
        // the step's notes feed the arp; it runs for the step's length (HOLD: until the next trig)
        arp::setFromTrig(tr.arp, tp);
        arp::build(tr.arp, tr.arpCfg);
        const bool hold = tr.arpCfg.hold.load(std::memory_order_relaxed) != 0;
        arp::start(tr.arp, tr.arpCfg, tp, offset, hold ? -1.0 : (double)tp.gateSamples, false, sr, bpm.load());
        tr.ratchLeft = 0;
        return;
    }
    int rat = std::clamp((int)s.ratchet, 1, 8);
    if (rat > 1) {
        tp.gateSamples = std::min(tp.gateSamples, sps / rat * 0.8f);
        tr.ratchLeft = rat - 1; tr.ratchInterval = sps / rat; tr.ratchCount = tr.ratchInterval; tr.ratchTP = tp;
    } else tr.ratchLeft = 0;
    emit(t, tp, offset);
}

void Engine::arpRebuild(int t) { arp::build(tracks[t].arp, tracks[t].arpCfg); }

void Engine::runArps(int n) {
    const float b = bpm.load();
    for (int t = 0; t < kTracks; ++t) {
        Track &tr = tracks[t];
        arp::State &A = tr.arp;
        if (!A.running) continue;
        if (!tr.arpCfg.on.load(std::memory_order_relaxed)) { A.running = false; continue; }
        if (A.live && A.nheld == 0 && !tr.arpCfg.hold.load(std::memory_order_relaxed)) { A.running = false; continue; }
        if (A.builtMode != tr.arpCfg.mode.load(std::memory_order_relaxed) || A.builtOct != tr.arpCfg.oct.load(std::memory_order_relaxed)) arp::build(A, tr.arpCfg);
        const bool muted = tr.mute.load(std::memory_order_relaxed) && !A.live;
        arp::run(A, tr.arpCfg, n, sr, b,
            [&](int off, int note, float gs) {
                if (muted) return;
                TrigParams tp = A.tp;
                tp.note = note; tp.notes[0] = note; tp.nnotes = 1; tp.chord = 0; tp.gateSamples = gs;
                emit(t, tp, off);
            },
            [&]() { return rng.uni(); });
    }
    // arp notes were added after the sequencer's events: keep each block's events in time order
    std::stable_sort(evs, evs + nev, [](const Ev &a, const Ev &b) { return a.offset < b.offset; });
}

void Engine::runSequencer(int n) {
    clickAt = -1;
    if (!playing.load(std::memory_order_relaxed)) return;
    const double stepsPerSample = bpm.load() / 60.0 * 4.0 / sr;
    const double sw = clampf(swing.load(), 50.f, 75.f) / 100.0 * 2.0 - 1.0;
    for (int i = 0; i < n; ++i) {
        int cp = curPattern.load(std::memory_order_relaxed);
        const Pattern *P = &patterns[cp];
        // bar boundary (master length = longest track): pattern queue / song advance
        {
            int masterLen = 1;
            for (int t = 0; t < kTracks; ++t) {
                int m = 1 << std::clamp((int)P->res[t], 0, 2);
                masterLen = std::max(masterLen, (std::clamp((int)P->length[t], 1, kMaxSteps) + m - 1) / m);
            }
            double rel = songPos - (double)patStart;
            long long boundaryAbs = patStart + ((long long)(rel / masterLen) + 1) * masterLen;
            if (songPos >= (double)boundaryAbs - 0.5 && boundaryAbs != lastBoundary) {
                lastBoundary = boundaryAbs;
                int next = cp; bool reset = false;
                if (songMode.load(std::memory_order_relaxed) && songLen.load() > 0) {
                    int row = songRow.load(), rep = songRepeat.load() + 1;
                    if (rep >= std::max(1, (int)songRep[row])) {
                        rep = 0; ++row;
                        if (row >= songLen.load()) {
                            if (songLoop.load()) row = 0;
                            else { stopNow(); relPos.store(0.0); return; }
                        }
                        next = std::clamp((int)songPat[row], 0, kPatterns - 1);
                        reset = true;
                    }
                    songRow.store(row); songRepeat.store(rep);
                } else {
                    int q = queuedPattern.load(std::memory_order_relaxed);
                    if (q != cp && q >= 0 && q < kPatterns) { next = q; reset = true; }
                }
                if (reset) {
                    patStart = boundaryAbs;
                    for (auto &tr : tracks) { tr.nextK = 0; tr.ratchLeft = 0; tr.skipK.store(-1); }
                    curPattern.store(next); queuedPattern.store(next); cp = next; P = &patterns[cp];
                }
            }
        }
        for (int t = 0; t < kTracks; ++t) {
            Track &tr = tracks[t];
            int len = std::clamp((int)P->length[t], 1, kMaxSteps);
            const int mult = 1 << std::clamp((int)P->res[t], 0, 2);
            const double tpos = (songPos - (double)patStart) * mult;   // position in this track's steps
            for (int guard = 0; guard < 8; ++guard) {
                long long k = tr.nextK;
                const Step &s = P->steps[t][(int)(k % len)];
                double off = (s.on ? s.micro / 24.0 : 0.0) + ((k & 1) ? sw : 0.0);
                if (tpos >= (double)k + off) { fireStep(t, k, i, mult); tr.nextK = k + 1; }
                else break;
            }
            { long long sk = tr.skipK.load(std::memory_order_relaxed); if (sk >= 0 && sk + 1 < tr.nextK) tr.skipK.store(-1, std::memory_order_relaxed); }
            if (tr.ratchLeft > 0) {
                tr.ratchCount -= 1.f;
                if (tr.ratchCount <= 0.f) {
                    if (!tr.mute.load(std::memory_order_relaxed)) emit(t, tr.ratchTP, i);
                    --tr.ratchLeft; tr.ratchCount += tr.ratchInterval;
                }
            }
        }
        if (click.load(std::memory_order_relaxed)) {
            long long beat = (long long)std::floor(songPos / 4.0);
            if (beat != lastClickBeat) {
                lastClickBeat = beat; clickEnv = 0.45f; clickPh = 0.f;
                clickFreq = (beat % 4 == 0) ? 1760.f : 1175.f;
                clickAt = i;
            }
        }
        songPos += stepsPerSample;
    }
    relPos.store(songPos - (double)patStart, std::memory_order_relaxed);
}

void Engine::advanceMatrix(int t, int n) {
    Track &tr = tracks[t];
    const float *a = tr.active;
    // AD mod envelope
    if (tr.modEnvStage == 1) {
        tr.modEnv += n / (expo(a[TP_MENV_A], 0.0005f, 4.f) * sr);
        if (tr.modEnv >= 1.f) { tr.modEnv = 1.f; tr.modEnvStage = 2; }
    } else if (tr.modEnvStage == 2) {
        tr.modEnv *= std::pow(decayCoef(expo(a[TP_MENV_D], 0.01f, 8.f), sr), (float)n);
        if (tr.modEnv < 1e-4f) { tr.modEnv = 0.f; tr.modEnvStage = 0; }
    }
    // free-running track LFO
    tr.modLfoPh += expo(a[TP_MLFO_RATE], 0.05f, 30.f) * n / sr;
    if (tr.modLfoPh >= 1.0) { tr.modLfoPh -= std::floor(tr.modLfoPh); tr.modLfoSh = rng.next(); }
    float f = (float)tr.modLfoPh;
    switch (std::clamp((int)(a[TP_MLFO_SHAPE] * 4.99f), 0, 4)) {
        case 0: tr.modLfoVal = fsin2pi(f); break;
        case 1: tr.modLfoVal = 1.f - 4.f * std::fabs(f - 0.5f); break;
        case 2: tr.modLfoVal = 2.f * f - 1.f; break;
        case 3: tr.modLfoVal = f < 0.5f ? 1.f : -1.f; break;
        default: tr.modLfoVal = tr.modLfoSh;
    }
    tr.envOut.store(tr.modEnv, std::memory_order_relaxed);
}

void Engine::computeMatrix(int t) {
    Track &tr = tracks[t];
    std::memset(tr.matMod, 0, sizeof(tr.matMod));
    for (int k = 0; k < kModSlots; ++k) {
        const int src = tr.modSrc[k], dst = tr.modDst[k];
        if (src <= MS_NONE || src >= MS_COUNT || dst < 0 || dst >= kModDestMax) continue;
        const float amt = (clampf(tr.active[TP_MOD_AMT0 + k] + trackMod[t][TP_MOD_AMT0 + k], 0.f, 1.f) - 0.5f) * 2.f;   // amounts can be LFO'd
        if (std::fabs(amt) < 0.005f) continue;
        float v = 0.f;
        switch (src) {
            case MS_ENV: v = tr.modEnv; break;
            case MS_LFO: v = tr.modLfoVal; break;
            case MS_VEL: v = tr.lastVel; break;
            case MS_NOTE: v = tr.lastNote; break;
            case MS_RAND: v = tr.lastRnd; break;
            default: v = lfoVal[src - MS_GLFO1].load(std::memory_order_relaxed);
        }
        tr.matMod[dst] += v * amt;
    }
}

void Engine::runLfos(int n) {
    std::memset(trackMod, 0, sizeof(trackMod)); std::memset(masterMod, 0, sizeof(masterMod));
    static const double kDivSteps[9] = {0.5, 1, 2, 4, 8, 16, 32, 64, 128};
    const bool play = playing.load(std::memory_order_relaxed);
    for (int k = 0; k < kLfos; ++k) {
        Lfo &L = lfos[k];
        bool used = false;
        for (int d = 0; d < 3; ++d) used |= L.dest[d] >= 0 && L.depth[d] != 0.f;
        double total;
        if (L.sync && play) {
            double div = kDivSteps[std::clamp((int)(L.rate * 8.99f), 0, 8)];
            total = songPos / div;
        } else {
            float hz = expo(L.rate, 0.02f, 20.f);
            if (L.retrig) {
                int dt = L.dest[0] >= 0 && L.dest[0] < kTracks * kDestStride ? L.dest[0] / kDestStride : -1;
                if (dt >= 0) { int c = tracks[dt].trigCount.load(std::memory_order_relaxed); if (c != L.lastTrig) { L.lastTrig = c; L.phase = std::floor(L.phase) + 1.0; } }
            }
            L.phase += hz * n / sr;
            total = L.phase;
        }
        long long cyc = (long long)std::floor(total);
        float f = (float)(total - (double)cyc);
        if (cyc != L.cycle) { L.cycle = cyc; L.shPrev = L.sh; L.sh = rng.next(); }
        float v = 0.f;
        switch (L.wave) {
            case 0: v = std::sin(kTwoPi * f); break;
            case 1: v = 1.f - 4.f * std::fabs(f - 0.5f); break;
            case 2: v = 2.f * f - 1.f; break;
            case 3: v = 1.f - 2.f * f; break;
            case 4: v = f < 0.5f ? 1.f : -1.f; break;
            case 5: v = L.sh; break;
            default: { float sm = f * f * (3.f - 2.f * f); v = L.shPrev + (L.sh - L.shPrev) * sm; }
        }
        lfoVal[k].store(v, std::memory_order_relaxed);
        if (!used) continue;
        for (int d = 0; d < 3; ++d) {
            int dst = L.dest[d];
            if (dst < 0 || L.depth[d] == 0.f) continue;
            float m = v * L.depth[d] * 0.5f;
            if (dst < kTracks * kDestStride) { int pi = dst % kDestStride; if (pi < kTrackParams) trackMod[dst / kDestStride][pi] += m; }
            else if (dst >= 1000 && dst < 1000 + kMasterParams) masterMod[dst - 1000] += m;
        }
    }
    for (int i = 0; i < kMasterParams; ++i) mEff[i] = clampf(master[i] + masterMod[i], 0.f, 1.f);
}

void Engine::process(float *out, int frames) {
    int done = 0;
    while (done < frames) {
        const int n = std::min(256, frames - done);
        nev = 0;
        Cmd c;
        while (cmds.pop(c)) handleCmd(c);
        runSequencer(n);
        runArps(n);
        if (trigHook) {
            for (int e = 0; e < nev; ++e) {
                if (evs[e].kind == 1) continue;   // lock-only steps play no note
                trigHook(trigUser, evs[e].track, done + std::clamp(evs[e].offset, 0, n - 1), evs[e].tp, evs[e].tp.vel < 0.f);
            }
        }
        runLfos(n);
        g_insertSps.store(sr * 60.f / (bpm.load() * 4.f), std::memory_order_relaxed);
#ifdef TS_WITH_SURGE
        surgeSetTempo(bpm.load());
#endif

        std::memset(busL, 0, sizeof(float) * n); std::memset(busR, 0, sizeof(float) * n);
        std::memset(dlyL, 0, sizeof(float) * n); std::memset(dlyR, 0, sizeof(float) * n);
        std::memset(revL, 0, sizeof(float) * n); std::memset(revR, 0, sizeof(float) * n);

        const int keyTrack = (int)std::lround(mEff[MP_CKEY] * 8.f) - 1;   // -1 = master itself
        std::memset(keyBuf, 0, sizeof(float) * n);
        bool anySolo = false;
        for (auto &tr : tracks) anySolo |= tr.solo.load(std::memory_order_relaxed);
        for (int t = 0; t < kTracks; ++t) {
            Track &tr = tracks[t];
            Machine *m = tr.mach;
            advanceMatrix(t, n);
            computeMatrix(t);
            for (int i = 0; i < kTrackParams; ++i) tr.eff[i] = clampf(tr.active[i] + trackMod[t][i] + tr.matMod[i], 0.f, 1.f);
            std::memset(tbufL, 0, sizeof(float) * n); std::memset(tbufR, 0, sizeof(float) * n);
            int pos = 0;
            for (int e = 0; e < nev; ++e) {
                if (evs[e].track != t) continue;
                int off = std::clamp(evs[e].offset, 0, n);
                if (off > pos) { m->render(tbufL + pos, tbufR + pos, off - pos, tr.eff); pos = off; }
                if (evs[e].tp.vel < 0.f) { m->noteOff(evs[e].tp.note); continue; }
                std::memcpy(tr.active, evs[e].tp.p, sizeof(tr.active));
                if (evs[e].kind == 1) {   // lock-only step: new sound settings, no new note
                    computeMatrix(t);
                    for (int i = 0; i < kTrackParams; ++i) tr.eff[i] = clampf(tr.active[i] + trackMod[t][i] + tr.matMod[i], 0.f, 1.f);
                    continue;
                }
                // per-trigger mod sources: velocity, note, random, envelope restart
                tr.lastVel = evs[e].tp.vel;
                tr.lastNote = clampf((evs[e].tp.note - 60) / 24.f, -1.f, 1.f);
                tr.lastRnd = evs[e].tp.rnd > -1.5f ? evs[e].tp.rnd : rng.next();
                tr.modEnvStage = 1;
                if (tr.active[TP_MENV_A] < 0.02f) { tr.modEnv = 1.f; tr.modEnvStage = 2; }
                computeMatrix(t);
                for (int i = 0; i < kTrackParams; ++i) tr.eff[i] = clampf(tr.active[i] + trackMod[t][i] + tr.matMod[i], 0.f, 1.f);
                TrigParams tm = evs[e].tp;
                std::memcpy(tm.p, tr.eff, sizeof(tm.p));
                m->trigger(tm);
                tr.trigCount.fetch_add(1, std::memory_order_relaxed);
            }
            if (pos < n) m->render(tbufL + pos, tbufR + pos, n - pos, tr.eff);
            tr.ins[0].process(tbufL, tbufR, n, tr.eff + 16, tr.eff + 40);
            tr.ins[1].process(tbufL, tbufR, n, tr.eff + 20, tr.eff + 44);

            // mixer (gains ramp over the block to avoid zipper noise)
            float lv = tr.eff[TP_LEVEL]; lv = lv * lv * 1.6f;
            if (anySolo && !tr.solo.load(std::memory_order_relaxed)) lv = 0.f;
            float pa = clampf(tr.eff[TP_PAN], 0.f, 1.f) * kPi * 0.5f;
            float tgL = std::cos(pa) * 1.41421f * lv, tgR = std::sin(pa) * 1.41421f * lv;
            float tgD = tr.eff[TP_DLY] * tr.eff[TP_DLY], tgV = tr.eff[TP_REV] * tr.eff[TP_REV];
            float gL = gTrkL[t], gR = gTrkR[t], gD = gTrkD[t], gV = gTrkV[t];
            const float inv = 1.f / n;
            const float dL = (tgL - gL) * inv, dR = (tgR - gR) * inv, dD = (tgD - gD) * inv, dV = (tgV - gV) * inv;
            float tpk = tr.peak.load(std::memory_order_relaxed) * 0.9f;
            float *ownL = nullptr, *ownR = nullptr;
            if (route[t].load(std::memory_order_relaxed) == 1 && trackOutL[t] && trackOutR[t]) { ownL = trackOutL[t] + done; ownR = trackOutR[t] + done; }
            for (int i = 0; i < n; ++i) {
                gL += dL; gR += dR; gD += dD; gV += dV;
                float l = tbufL[i] * gL, r = tbufR[i] * gR;
                float a = std::max(std::fabs(l), std::fabs(r)); if (a > tpk) tpk = a;
                if (t == keyTrack) keyBuf[i] = std::max(std::fabs(tbufL[i]), std::fabs(tbufR[i])) * lv;
                if (ownL) { ownL[i] += l; ownR[i] += r; } else { busL[i] += l; busR[i] += r; }
                dlyL[i] += l * gD; dlyR[i] += r * gD;
                revL[i] += l * gV; revR[i] += r * gV;
            }
            tr.peak.store(tpk, std::memory_order_relaxed);
            gTrkL[t] = tgL; gTrkR[t] = tgR; gTrkD[t] = tgD; gTrkV[t] = tgV;
        }

        // master FX
        const float sps = sr * 60.f / (bpm.load() * 4.f);
        const bool dub = fxOn[FX_DUB].load(std::memory_order_relaxed);
        const bool freeze = fxOn[FX_FREEZE].load(std::memory_order_relaxed);
        // send effects: whole blocks (Dub throw feeds the mix into send A, Freeze stops new input to send B)
        if (dub) for (int i = 0; i < n; ++i) { dlyL[i] += busL[i] * 0.35f; dlyR[i] += busR[i] * 0.35f; }
        if (freeze) { std::memset(revL, 0, sizeof(float) * n); std::memset(revR, 0, sizeof(float) * n); }
        for (int s2 = 0; s2 < 2; ++s2) {
            float c[kInsertControls];
            for (int k = 0; k < kInsertControls; ++k) c[k] = mEff[kSendParams[s2][k]];
            if (sendFx[s2].type()) sendFx[s2].slot.process(s2 ? revL : dlyL, s2 ? revR : dlyR, n, c);
            else { std::memset(s2 ? revL : dlyL, 0, sizeof(float) * n); std::memset(s2 ? revR : dlyR, 0, sizeof(float) * n); }
        }
        const float dlev = mEff[MP_DLEVEL] * 1.2f * (dub ? 1.4f : 1.f);
        const float rlev = mEff[MP_RLEVEL] * 1.2f;
        const float drv = 1.f + mEff[MP_DRIVE] * 6.f;
        const float vol = mEff[MP_VOLUME] * mEff[MP_VOLUME] * 1.25f;
        // compressor settings
        // pumping bus compressor: Amount sets threshold + ratio + auto make-up, Speed sets release
        const float cAmt = mEff[MP_CAMT];
        const float cThr = -4.f - cAmt * 30.f;
        const float cSlope = 1.f - 1.f / (2.f + cAmt * 18.f);
        const float cAtk = 1.f - std::exp(-1.f / (0.002f * sr));
        const float cRel = 1.f - std::exp(-1.f / (expo(mEff[MP_CSPEED], 0.03f, 0.8f) * sr));
        const float cMake = cAmt * 9.f, cMix = mEff[MP_CMIX];
        float grMax = 0.f;
        // performance FX: detect newly pressed buffer effects (repeat / reverse / tape stop)
        const int pbSize = (int)pbL.size();
        for (int id = 0; id < FX_COUNT; ++id) {
            if (!fxIsBuffer(id)) continue;
            bool on = fxOn[id].load(std::memory_order_relaxed);
            if (on && !prevOn[id]) {
                bufMode = genMode = id; fxT = 0; fxStart = pw; readPos = pw - 1; tapeRate = 1.f; segT = 0;
                float st = id == FX_REP4 ? 4.f : id == FX_REP8 ? 2.f : id == FX_REP16 ? 1.f : id == FX_REP32 ? 0.5f
                         : id == FX_REP8T ? 4.f / 3.f : id == FX_REP16T ? 2.f / 3.f : 1.f;
                repLen = std::max(64, (int)(st * sps));
                segLen = std::max(64, (int)sps);
            }
            prevOn[id] = on;
        }
        if (bufMode >= 0 && !fxOn[bufMode].load(std::memory_order_relaxed)) bufMode = -1;
        const bool fFilter = fxOn[FX_FILTER].load(std::memory_order_relaxed);
        const bool fCrush = fxOn[FX_CRUSH].load(std::memory_order_relaxed);
        const bool fGate = fxOn[FX_GATE].load(std::memory_order_relaxed);
        const bool fLofi = fxOn[FX_LOFI].load(std::memory_order_relaxed);
        auto fx = [&](int id) { return fxOn[id].load(std::memory_order_relaxed); };
        const bool fKL = fx(FX_KILLLOW), fKM = fx(FX_KILLMID), fKH = fx(FX_KILLHIGH);
        const bool fPump = fx(FX_PUMP), fRing = fx(FX_RING), fFl = fx(FX_FLANGE), fDist = fx(FX_DIST), fMono = fx(FX_MONO), fWide = fx(FX_WIDE);
        {
            float x = fxX.load(), y = fxY.load();
            float q = 0.7f + y * 8.f;
            float fc = x < 0.5f ? expo(x * 2.f, 60.f, 20000.f) : expo((x - 0.5f) * 2.f, 20.f, 12000.f);
            pfL.set(fc, q, sr); pfR.set(fc, q, sr);
        }
        const bool filterHP = fxX.load() >= 0.5f;
        const double stepsPerSample = 1.0 / sps;
        if (playing.load(std::memory_order_relaxed)) gatePh = songPos - n * stepsPerSample;
        const float ramp = 1.f / 256.f;
        float pk = peak.load(std::memory_order_relaxed) * 0.9f;
        for (int i = 0; i < n; ++i) {
            const float dl = dlyL[i], dr = dlyR[i], rl = revL[i], rr = revR[i];
            float L = busL[i] + dl * dlev + rl * rlev;
            float R = busR[i] + dr * dlev + rr * rlev;
            L = dcL.hp(L); R = dcR.hp(R);

            // ---- buffer effects
            pbL[pw] = L; pbR[pw] = R;
            float target = bufMode >= 0 ? 1.f : 0.f;
            bufMix += clampf(target - bufMix, -ramp, ramp);
            if (genMode >= 0 && bufMix > 0.f) {
                float bl = L, br = R;
                const bool isRep = genMode <= FX_REP32 || genMode == FX_REP8T || genMode == FX_REP16T;
                if (isRep) {
                    if (fxT >= repLen) {
                        int ph = (int)(fxT % repLen);
                        int idx = (fxStart + ph) % pbSize;
                        float w = std::min(1.f, std::min(ph / 64.f, (repLen - ph) / 64.f));
                        bl = pbL[idx] * w; br = pbR[idx] * w;
                    }
                } else if (genMode == FX_REVERSE) {
                    long long back = std::min<long long>(fxT, pbSize - 2);
                    int idx = (int)(((long long)fxStart - back) % pbSize); if (idx < 0) idx += pbSize;
                    float w = std::min(1.f, fxT / 64.f);
                    bl = pbL[idx] * w + L * (1.f - w); br = pbR[idx] * w + R * (1.f - w);
                } else if (genMode == FX_GLITCH) {
                    long long st = segT % segLen;
                    if (st == 0) {
                        segStart = pw;
                        float r = rng.uni();
                        segMode = r < 0.25f ? 0 : (r < 0.8f ? 1 : 2);
                        static const float kFr[3] = {0.25f, 0.5f, 1.f};
                        segL = std::max(32, (int)(segLen * kFr[std::min(2, (int)(rng.uni() * 3.f))]));
                    }
                    if (segMode != 0) {
                        int ph = (int)(st % segL);
                        int idx = segMode == 1 ? segStart - segL + ph : segStart - 1 - ph;
                        idx %= pbSize; if (idx < 0) idx += pbSize;
                        float w = std::min(1.f, std::min(ph / 32.f, (segL - ph) / 32.f));
                        bl = pbL[idx] * w; br = pbR[idx] * w;
                    }
                    ++segT;
                } else if (genMode == FX_HALF) {
                    readPos += 0.5;
                    double lag = (double)pw - readPos; if (lag < 0) lag += pbSize;
                    if (lag > pbSize - 2048) readPos = pw - 1;
                    double rp = readPos; while (rp < 0) rp += pbSize; while (rp >= pbSize) rp -= pbSize;
                    int i0 = (int)rp; float fr = (float)(rp - i0); int i1 = (i0 + 1) % pbSize;
                    float w = std::min(1.f, fxT / 64.f);
                    bl = (pbL[i0] + (pbL[i1] - pbL[i0]) * fr) * w + L * (1.f - w);
                    br = (pbR[i0] + (pbR[i1] - pbR[i0]) * fr) * w + R * (1.f - w);
                } else { // tape stop
                    readPos += tapeRate;
                    tapeRate = std::max(0.f, tapeRate - 1.f / (0.9f * sr));
                    double rp = readPos; while (rp < 0) rp += pbSize; while (rp >= pbSize) rp -= pbSize;
                    int i0 = (int)rp; float fr = (float)(rp - i0); int i1 = (i0 + 1) % pbSize;
                    float g = std::min(1.f, tapeRate * 3.f);
                    bl = (pbL[i0] + (pbL[i1] - pbL[i0]) * fr) * g; br = (pbR[i0] + (pbR[i1] - pbR[i0]) * fr) * g;
                }
                ++fxT;
                L = L + (bl - L) * bufMix; R = R + (br - R) * bufMix;
            } else if (bufMix <= 0.f) genMode = -1;
            if (++pw >= pbSize) pw = 0;

            // ---- lo-fi wobble
            mixLofi += clampf((fLofi ? 1.f : 0.f) - mixLofi, -ramp, ramp);
            wowL[ww] = L; wowR[ww] = R;
            if (mixLofi > 0.f) {
                wowPh += 0.7f / sr; if (wowPh >= 1.f) wowPh -= 1.f;
                flutPh += 6.3f / sr; if (flutPh >= 1.f) flutPh -= 1.f;
                float d = 0.006f * sr * (1.f + 0.45f * std::sin(kTwoPi * wowPh) + 0.08f * std::sin(kTwoPi * flutPh));
                float rp = (float)ww - d; if (rp < 0) rp += 4096.f;
                int i0 = (int)rp & 4095; float fr = rp - std::floor(rp); int i1 = (i0 + 1) & 4095;
                float wl = lofiL.lp(softclip((wowL[i0] + (wowL[i1] - wowL[i0]) * fr) * 1.3f)) + rng.next() * 0.003f;
                float wr = lofiR.lp(softclip((wowR[i0] + (wowR[i1] - wowR[i0]) * fr) * 1.3f)) + rng.next() * 0.003f;
                L += (wl - L) * mixLofi; R += (wr - R) * mixLofi;
            }
            ww = (ww + 1) & 4095;

            // ---- kill EQ (3-band isolator)
            gLow += clampf((fKL ? 0.f : 1.f) - gLow, -ramp, ramp);
            gMid += clampf((fKM ? 0.f : 1.f) - gMid, -ramp, ramp);
            gHigh += clampf((fKH ? 0.f : 1.f) - gHigh, -ramp, ramp);
            if (gLow < 1.f || gMid < 1.f || gHigh < 1.f) {
                float lo = kLoL.lp(L), hi = kHiL.hp(L); L = lo * gLow + (L - lo - hi) * gMid + hi * gHigh;
                lo = kLoR.lp(R); hi = kHiR.hp(R); R = lo * gLow + (R - lo - hi) * gMid + hi * gHigh;
            } else { kLoL.lp(L); kHiL.hp(L); kLoR.lp(R); kHiR.hp(R); }
            // ---- DJ filter
            mixFilter += clampf((fFilter ? 1.f : 0.f) - mixFilter, -ramp, ramp);
            {
                float a, b, c;
                pfL.proc(L, a, b, c); float fl = filterHP ? c : a;
                pfR.proc(R, a, b, c); float fr = filterHP ? c : a;
                if (mixFilter > 0.f) { L += (fl - L) * mixFilter; R += (fr - R) * mixFilter; }
            }
            // ---- flanger
            mixFlange += clampf((fFl ? 1.f : 0.f) - mixFlange, -ramp, ramp);
            {
                flPh += 0.25f / sr; if (flPh >= 1.f) flPh -= 1.f;
                float d = (0.0005f + 0.0055f * (0.5f + 0.5f * std::sin(kTwoPi * flPh))) * sr;
                float rp = (float)flW - d; if (rp < 0) rp += 2048.f;
                int i0 = (int)rp & 2047; float fr = rp - std::floor(rp); int i1 = (i0 + 1) & 2047;
                float yl = flL[i0] + (flL[i1] - flL[i0]) * fr, yr = flR[i0] + (flR[i1] - flR[i0]) * fr;
                flL[flW] = L + yl * 0.65f * mixFlange; flR[flW] = R + yr * 0.65f * mixFlange; flW = (flW + 1) & 2047;
                if (mixFlange > 0.f) { L += ((L + yl) * 0.7f - L) * mixFlange; R += ((R + yr) * 0.7f - R) * mixFlange; }
            }
            // ---- ring mod
            mixRing += clampf((fRing ? 1.f : 0.f) - mixRing, -ramp, ramp);
            ringPh += 330.f / sr; if (ringPh >= 1.f) ringPh -= 1.f;
            if (mixRing > 0.f) { float c = std::sin(kTwoPi * ringPh); L += (L * c - L) * mixRing; R += (R * c - R) * mixRing; }
            // ---- distortion
            mixDist += clampf((fDist ? 1.f : 0.f) - mixDist, -ramp, ramp);
            if (mixDist > 0.f) {
                float dl = distL.lp(softclip(L * 6.f) * 0.5f), dr = distR.lp(softclip(R * 6.f) * 0.5f);
                L += (dl - L) * mixDist; R += (dr - R) * mixDist;
            }
            // ---- bit crush
            mixCrush += clampf((fCrush ? 1.f : 0.f) - mixCrush, -ramp, ramp);
            if (mixCrush > 0.f) {
                if (++crC >= 8) { crC = 0; crL = std::round(L * 24.f) / 24.f; crR = std::round(R * 24.f) / 24.f; }
                L += (crL - L) * mixCrush; R += (crR - R) * mixCrush;
            }
            // ---- trance gate (1/16)
            gatePh += stepsPerSample;
            mixGate += clampf((fGate ? 1.f : 0.f) - mixGate, -ramp, ramp);
            {
                float ph = (float)(gatePh - std::floor(gatePh));
                gateS += ((ph < 0.5f ? 1.f : 0.f) - gateS) * 0.02f;
                if (mixGate > 0.f) { float g = 1.f - mixGate * (1.f - gateS); L *= g; R *= g; }
            }
            // ---- sidechain-style pump (quarter notes)
            mixPump += clampf((fPump ? 1.f : 0.f) - mixPump, -ramp, ramp);
            if (mixPump > 0.f) {
                double q = gatePh / 4.0; float ph = (float)(q - std::floor(q));
                float e = std::min(1.f, ph / 0.55f); e = 0.08f + 0.92f * e * e;
                float g = 1.f - mixPump * (1.f - e); L *= g; R *= g;
            }
            // ---- mono / wide
            mixMono += clampf((fMono ? 1.f : 0.f) - mixMono, -ramp, ramp);
            mixWide += clampf((fWide ? 1.f : 0.f) - mixWide, -ramp, ramp);
            if (mixMono > 0.f || mixWide > 0.f) {
                float mid = (L + R) * 0.5f, side = (L - R) * 0.5f;
                side *= (1.f - mixMono) * (1.f + mixWide);
                L = mid + side; R = mid - side;
            }
            // ---- master FX chain (4 slots), processed per sample through a 1-sample block
            for (int s2 = 0; s2 < 4; ++s2) mfx[s2].tick(L, R, mEff + MP_FX0 + s2 * 4, mEff + 40 + s2 * 4);
            // ---- pumping compressor (peak detector, smoothed gain reduction; optional key track)
            {
                float x = keyTrack >= 0 ? keyBuf[i] : std::max(std::fabs(L), std::fabs(R));
                float lvl = 20.f * std::log10(x + 1e-9f);
                float over = lvl - cThr, target = 0.f;
                if (over >= 3.f) target = over * cSlope;
                else if (over > -3.f) target = (over + 3.f) * (over + 3.f) / 12.f * cSlope;
                compGRs += (target - compGRs) * (target > compGRs ? cAtk : cRel);
                if (compGRs > grMax) grMax = compGRs;
                if (cMix > 0.f) {
                    float g = std::pow(10.f, (cMake - compGRs) / 20.f);
                    L = L + (L * g - L) * cMix; R = R + (R * g - R) * cMix;
                }
            }
            L = softclip(L * drv) * vol; R = softclip(R * drv) * vol;
            if (clickEnv > 1e-4f && (clickAt < 0 || i >= clickAt)) {
                clickPh += clickFreq / sr; if (clickPh >= 1.f) clickPh -= 1.f;
                float c = std::sin(kTwoPi * clickPh) * clickEnv; clickEnv *= 0.9985f;
                L += c; R += c;
            }
            out[(done + i) * 2] = L; out[(done + i) * 2 + 1] = R;
            float a = std::max(std::fabs(L), std::fabs(R)); if (a > pk) pk = a;
        }
        compGR.store(grMax, std::memory_order_relaxed);
        peak.store(pk, std::memory_order_relaxed);
        done += n;
    }
}

// ---------------------------------------------------------------- host sync + repeatable dice (plugin)

int Engine::scaledProb(int p, int t) const {
    if (p >= 100) return p;   // 100% steps are never touched, so the backbone stays solid
    const float d = clampf(density.load(std::memory_order_relaxed) + trackDensity[std::clamp(t, 0, kTracks - 1)].load(std::memory_order_relaxed) - 0.5f, 0.f, 1.f);
    if (d < 0.5f) return (int)std::lround(p * d * 2.f);
    return (int)std::lround(p + (100 - p) * (d - 0.5f) * 2.f);
}

static inline uint32_t mix32(uint32_t h) {
    h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16; return h;
}

/** Locked dice: the rolls for a step depend only on (seed, track, where the step sits in the song),
 *  so playing, looping or rendering the same part of the song gives the same result. */
void Engine::seedStep(int t, long long k, int mult, uint32_t salt) {
    if (diceMode.load(std::memory_order_relaxed) == 0) return;
    long long pos = patStart * (long long)mult + k;            // absolute position in this track's steps
    const int bars = diceBars.load(std::memory_order_relaxed);
    if (bars > 0) { long long period = (long long)bars * 16 * mult; pos %= period; if (pos < 0) pos += period; }
    uint32_t h = mix32((uint32_t)diceSeed.load(std::memory_order_relaxed) * 0x9e3779b9u + 0x1234567u);
    h = mix32(h ^ (uint32_t)(t * 0x85ebca6bu + mult * 0x27d4eb2fu + salt));
    h = mix32(h ^ (uint32_t)pos);
    h = mix32(h ^ (uint32_t)(pos >> 32));
    seqRng.s = h | 1u;
    seqRng.next();
}

int Engine::masterLenOf(int pattern) const {
    const Pattern &P = patterns[std::clamp(pattern, 0, kPatterns - 1)];
    int masterLen = 1;
    for (int t = 0; t < kTracks; ++t) {
        int m = 1 << std::clamp((int)P.res[t], 0, 2);
        masterLen = std::max(masterLen, (std::clamp((int)P.length[t], 1, kMaxSteps) + m - 1) / m);
    }
    return masterLen;
}

void Engine::locate(double pos) {
    songPos = pos; lastBoundary = -1; lastClickBeat = -1;
    const double p = std::max(0.0, pos);
    int cp = queuedPattern.load();
    if (songMode.load() && songLen.load() > 0) {
        // walk the song from the top (row 0 starts at the host's zero) to find the row we're in
        const int n = songLen.load();
        double total = 0;
        for (int r = 0; r < n; ++r) total += (double)masterLenOf(songPat[r]) * std::max(1, (int)songRep[r]);
        double q = p;
        if (q >= total) {
            if (songLoop.load() && total > 0) q = std::fmod(q, total);
            else { stopNow(); return; }
        }
        double acc = p - q;   // start of this pass through the song
        for (int r = 0; r < n; ++r) {
            const int ml = masterLenOf(songPat[r]);
            const int reps = std::max(1, (int)songRep[r]);
            if (q < (double)ml * reps || r == n - 1) {
                int rep = std::clamp((int)(q / ml), 0, reps - 1);
                songRow.store(r); songRepeat.store(rep);
                cp = std::clamp((int)songPat[r], 0, kPatterns - 1);
                patStart = (long long)std::llround(acc + (double)ml * rep);
                break;
            }
            q -= (double)ml * reps; acc += (double)ml * reps;
        }
    } else {
        const int ml = masterLenOf(cp);
        patStart = (long long)std::floor(p / ml) * ml;
    }
    curPattern.store(cp); queuedPattern.store(cp);
    const Pattern &P = patterns[cp];
    for (int t = 0; t < kTracks; ++t) {
        Track &tr = tracks[t];
        const int mult = 1 << std::clamp((int)P.res[t], 0, 2);
        const double tpos = (pos - (double)patStart) * mult;
        tr.nextK = tpos <= 0.0 ? 0 : (long long)std::ceil(tpos - 1e-6);
        tr.pre = true; tr.lpre = false; tr.ratchLeft = 0; tr.skipK.store(-1);
        if (!tr.arp.live) tr.arp.running = false;
    }
    playing.store(true);
}

void Engine::hostSync(bool hostPlaying, double ppq, double hostBpm) {
    if (hostBpm > 1.0) bpm.store((float)std::clamp(hostBpm, 20.0, 400.0));
    if (!hostPlaying) {
        if (hostWasPlaying || playing.load(std::memory_order_relaxed)) stopNow();
        hostWasPlaying = false;
        return;
    }
    const double pos = ppq * 4.0;   // quarter notes -> 1/16 steps
    if (!hostWasPlaying || !playing.load(std::memory_order_relaxed)) locate(pos);
    else {
        const double drift = pos - songPos;
        if (std::fabs(drift) > 0.25) locate(pos);        // loop, jump or scrub
        else songPos = pos;                               // tiny drift: just follow the host
    }
    hostWasPlaying = true;
}
