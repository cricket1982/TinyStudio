// TinyStudio plugin - audio processor
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace defs;

static const int kDiceBars[] = {0, 1, 2, 4, 8, 16};

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"density", 1}, "Chance density", NormalisableRange<float>(0.f, 1.f), 0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
            int p = roundToInt((v - .5f) * 200); return p == 0 ? String("as written") : (p > 0 ? "+" : "") + String(p) + "%"; })));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"fill", 1}, "Fill", false));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"pattern", 1}, "Pattern", StringArray{"A", "B", "C", "D", "E", "F", "G", "H"}, 0));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"dicelock", 1}, "Dice locked", false));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"seed", 1}, "Dice seed", 1, 999, 1));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"dicebars", 1}, "Dice repeat", StringArray{"Whole song", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars"}, 0));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"swing", 1}, "Swing", NormalisableRange<float>(50.f, 75.f), 50.f,
        AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return String(roundToInt(v)) + "%"; })));
    for (int t = 0; t < kTracks; ++t)
        l.add(std::make_unique<AudioParameterBool>(ParameterID{"mute" + String(t + 1), 1}, "Mute T" + String(t + 1), false));
    for (int t = 0; t < kTracks; ++t)
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{"tdens" + String(t + 1), 1}, "Density T" + String(t + 1), NormalisableRange<float>(0.f, 1.f), 0.5f,
            AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
                int p = roundToInt((v - .5f) * 200); return p == 0 ? String("as written") : (p > 0 ? "+" : "") + String(p) + "%"; })));
    return l;
}

TinyStudioProcessor::TinyStudioProcessor()
    : AudioProcessor(makeBuses()), params(*this, nullptr, "PARAMS", makeLayout()) {
    eng = std::make_unique<Engine>(48000.f);
    eng->trigHook = &TinyStudioProcessor::trigHookStatic;
    eng->trigUser = this;
    formats.registerBasicFormats();
    pDensity = params.getRawParameterValue("density");
    pFill = params.getRawParameterValue("fill");
    pPattern = params.getRawParameterValue("pattern");
    pDice = params.getRawParameterValue("dicelock");
    pSeed = params.getRawParameterValue("seed");
    pBars = params.getRawParameterValue("dicebars");
    pSwing = params.getRawParameterValue("swing");
    for (int t = 0; t < kTracks; ++t) pMute[t] = params.getRawParameterValue("mute" + juce::String(t + 1));
    for (int t = 0; t < kTracks; ++t) pTDens[t] = params.getRawParameterValue("tdens" + juce::String(t + 1));
    newProject();   // your saved default if there is one, otherwise the starter beat
}

TinyStudioProcessor::~TinyStudioProcessor() { eng->trigHook = nullptr; }

bool TinyStudioProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b) {
        const auto &s = layouts.outputBuses.getReference(b);
        if (!s.isDisabled() && s != juce::AudioChannelSet::stereo()) return false;
    }
    return layouts.inputBuses.isEmpty() || layouts.getMainInputChannelSet().isDisabled();
}

void TinyStudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    eng->drainCommands();
    eng->freeRetired();
    if (std::abs(sampleRate - currentRate) > 0.5 || eng->sr != (float)sampleRate) {
        currentRate = sampleRate;
        eng->setSampleRate((float)sampleRate);
        // machines precompute rate-dependent things: build them again at the new rate (audio is stopped here)
        for (int t = 0; t < kTracks; ++t) {
            Track &tr = eng->tracks[t];
            delete tr.mach;
            tr.mach = makeMachine(extras[t].machine, (float)sampleRate, &tr.slot);
            tr.machineId = extras[t].machine;
        }
    }
    interleaved.assign((size_t)juce::jmax(64, samplesPerBlock) * 2, 0.f);
    pendingOffs.clear(); pendingOffs.reserve(512);
    midiOutBuf.ensureSize(4096);
}

// ---------------------------------------------------------------- MIDI out
void TinyStudioProcessor::trigHookStatic(void *user, int track, int frame, const TrigParams &tp, bool noteOff) {
    static_cast<TinyStudioProcessor *>(user)->onTrig(track, frame, tp, noteOff);
}

void TinyStudioProcessor::onTrig(int track, int frame, const TrigParams &tp, bool noteOff) {
    if (!midiOut.load(std::memory_order_relaxed)) return;
    const int ch = track + 1;
    frame += hookBase;
    if (noteOff) { midiOutBuf.addEvent(juce::MidiMessage::noteOff(ch, juce::jlimit(0, 127, tp.note)), frame); return; }
    int notes[8]; int nn = 0;
    if (tp.nnotes > 1) { for (int k = 0; k < tp.nnotes && k < 4; ++k) if (tp.notes[k] >= 0) notes[nn++] = tp.notes[k]; }
    else {
        const int c = juce::jlimit(0, 8, tp.chord);
        for (int k = 0; k < 4; ++k) { int iv = arp::kChordIv[c][k]; if (iv >= -12) notes[nn++] = tp.note + iv; }
    }
    const juce::uint8 vel = (juce::uint8)juce::jlimit(1, 127, juce::roundToInt(tp.vel * 127.f));
    for (int k = 0; k < nn; ++k) {
        const int note = juce::jlimit(0, 127, notes[k]);
        midiOutBuf.addEvent(juce::MidiMessage::noteOn(ch, note, vel), frame);
        if (tp.gateSamples > 0 && pendingOffs.size() < 1000)
            pendingOffs.push_back({ch, note, blockStartFrame + frame + (long long)juce::jmax(1.f, tp.gateSamples)});
    }
}

// ---------------------------------------------------------------- audio
void TinyStudioProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if ((int)interleaved.size() < n * 2) interleaved.assign((size_t)n * 2, 0.f);   // host sent a bigger block than promised
    buffer.clear();

    // ---- host-automatable controls -> engine
    eng->density.store(pDensity->load(), std::memory_order_relaxed);
    eng->fill.store(pFill->load() > .5f);
    eng->swing.store(pSwing->load());
    eng->diceMode.store(pDice->load() > .5f ? 1 : 0);
    eng->diceSeed.store((int)pSeed->load());
    eng->diceBars.store(kDiceBars[juce::jlimit(0, 5, (int)pBars->load())]);
    {
        const int p = juce::jlimit(0, kPatterns - 1, (int)pPattern->load());
        if (p != lastPatternParam) {
            if (lastPatternParam >= 0 || !eng->playing.load()) {
                eng->queuedPattern.store(p);
                if (!eng->playing.load()) eng->curPattern.store(p);
            }
            lastPatternParam = p;
        }
    }
    for (int t = 0; t < kTracks; ++t) eng->trackDensity[t].store(pTDens[t]->load(), std::memory_order_relaxed);
    for (int t = 0; t < kTracks; ++t) {
        const bool m = pMute[t]->load() > .5f;
        if (m != lastMute[t]) { eng->tracks[t].mute.store(m); lastMute[t] = m; }
    }

    // ---- transport
    bool hp = false; double ppq = 0, bpm = 0;
    if (auto *ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            hp = pos->getIsPlaying();
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    }
    hostPlaying.store(hp); if (bpm > 0) hostBpm.store(bpm); hostPpq.store(ppq);
    if (followHost.load()) eng->hostSync(hp, ppq, bpm);
    else if (bpm > 0) eng->bpm.store((float)bpm);

    // ---- outputs
    float *ownL[kTracks] = {}, *ownR[kTracks] = {};
    for (int t = 0; t < kTracks; ++t) {
        auto *bus = getBus(false, 1 + t);
        if (bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() == 2) {
            auto sub = getBusBuffer(buffer, false, 1 + t);
            ownL[t] = sub.getWritePointer(0); ownR[t] = sub.getWritePointer(1);
        }
    }

    // ---- MIDI out: note-offs that fall in this block
    midiOutBuf.clear();
    for (size_t k = 0; k < pendingOffs.size();) {
        const long long at = pendingOffs[k].due - blockStartFrame;
        if (at < n) {
            midiOutBuf.addEvent(juce::MidiMessage::noteOff(pendingOffs[k].track, pendingOffs[k].note), (int)juce::jmax(0LL, at));
            pendingOffs[k] = pendingOffs.back(); pendingOffs.pop_back();
        } else ++k;
    }

    // ---- run the engine, split at incoming MIDI so live notes land on time
    auto run = [&](int a, int b) {
        if (b <= a) return;
        for (int t = 0; t < kTracks; ++t) {
            eng->trackOutL[t] = ownL[t] ? ownL[t] + a : nullptr;
            eng->trackOutR[t] = ownR[t] ? ownR[t] + a : nullptr;
        }
        hookBase = a;   // the hook reports frames relative to this call
        eng->process(interleaved.data() + (size_t)a * 2, b - a);
    };
    int pos = 0;
    for (const auto m : midi) {
        const auto msg = m.getMessage();
        const int at = juce::jlimit(0, n, m.samplePosition);
        if (at > pos) { run(pos, at); pos = at; }
        const int ch = msg.getChannel();
        const int t = ch >= 1 && ch <= 8 ? ch - 1 : uiStepTrack.load();
        int note = msg.getNoteNumber();
        if (extras[t].machine == 9) note = ((note - 60) % 64 + 64) % 64;   // slicer: C4 = slice 1
        if (msg.isNoteOn()) eng->post({C_NOTE_ON, t, note, msg.getFloatVelocity(), nullptr});
        else if (msg.isNoteOff()) eng->post({C_NOTE_OFF, t, note, 0, nullptr});
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) eng->post({C_PANIC, 0, 0, 0, nullptr});
    }
    run(pos, n);
    for (int t = 0; t < kTracks; ++t) { eng->trackOutL[t] = nullptr; eng->trackOutR[t] = nullptr; }

    // ---- main mix
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(1);
    for (int i = 0; i < n; ++i) { L[i] = interleaved[(size_t)i * 2]; R[i] = interleaved[(size_t)i * 2 + 1]; }

    midi.clear();
    if (midiOut.load()) midi.swapWith(midiOutBuf);
    blockStartFrame += n;
}

// ---------------------------------------------------------------- model helpers
void TinyStudioProcessor::setMachine(int t, int m, bool applyDefaults) {
    if (t < 0 || t >= kTracks) return;
    if (m == SURGEXT || m < 0 || m >= M_COUNT) m = M_SYNTH;   // Surge XT is Android-only: use the poly synth
    extras[t].machine = m;
    eng->freeRetired();
    Machine *mach = makeMachine(m, eng->sr, &eng->tracks[t].slot);
    eng->post({C_SET_MACHINE, t, m, 0, mach});
    if (applyDefaults) {
        // defs:: matters here: the member paramDefault(track, i) would read the wrong thing
        for (int i = 0; i < 12; ++i) setParam(t, i, defs::paramDefault(m, i));
        for (int i = 24; i < 40; ++i) setParam(t, i, defs::paramDefault(m, i));
        if (isPatchEngine(m)) applyPatch(t, sergePatch(getParam(t, 0)));
    }
}

void TinyStudioProcessor::applyPatch(int t, int k) {
    const int m = extras[t].machine;
    if (!isPatchEngine(m)) return;
    k = juce::jlimit(0, 7, k);
    setParam(t, 0, (k + .5f) / 8.f);
    for (auto &kv : presets(m)[(size_t)k]) setParam(t, kv.first, kv.second);
}

static int usableFx(int type) { type = juce::jlimit(0, awfx::count(), type); return awfx::numParams(type) <= kInsertControls ? type : 0; }

void TinyStudioProcessor::setInsert(int t, int slot, int type, bool applyDefaults) {
    type = usableFx(type);
    extras[t].insType[slot] = type;
    if (applyDefaults) for (int c = 0; c < kInsertControls; ++c) setParam(t, insIndex(slot, c), insDefault(type, c));
    eng->tracks[t].ins[slot].setType(type);
}

void TinyStudioProcessor::setMasterFx(int slot, int type, bool applyDefaults) {
    type = usableFx(type);
    mfxType[slot] = type;
    if (applyDefaults) for (int c = 0; c < kInsertControls; ++c) eng->master[insIndex(slot, c)] = insDefault(type, c);
    eng->mfx[slot].setType(type);
}

void TinyStudioProcessor::setSendFx(int slot, int type, bool applyDefaults) {
    type = usableFx(type);
    sendType[slot] = type;
    if (applyDefaults) for (int c = 0; c < kInsertControls; ++c) eng->master[kSendParams[slot][c]] = insDefault(type, c, false);
    eng->sendFx[slot].setType(type);
}

int TinyStudioProcessor::fxByName(const juce::var &v) { return v.isString() ? usableFx(awfx::find(v.toString().toStdString())) : 0; }

juce::String TinyStudioProcessor::paramName(int t, int i) const {
    const int m = extras[t].machine;
    if (m == PLAITS && i >= 3 && i <= 5) return plaitsModels()[(size_t)plaitsModel(eng->tracks[t].base[0])][(size_t)(i - 2)];
    auto sc = insSlot(i, 2);
    if (sc.first < 0) return defs::paramName(m, i);
    auto n = insName(extras[t].insType[sc.first], sc.second);
    return n.isEmpty() ? n : juce::String(sc.first == 0 ? "A " : "B ") + n;
}
float TinyStudioProcessor::paramDefault(int t, int i) const {
    auto sc = insSlot(i, 2);
    if (sc.first < 0) return defs::paramDefault(extras[t].machine, i);
    return insDefault(extras[t].insType[sc.first], sc.second);
}
juce::String TinyStudioProcessor::formatParam(int t, int i, float v) const {
    auto sc = insSlot(i, 2);
    if (sc.first < 0) return defs::formatParam(extras[t].machine, i, v);
    return formatInsert(extras[t].insType[sc.first], sc.second, v);
}
juce::String TinyStudioProcessor::masterParamName(int i) const {
    auto ss = sendSlot(i);
    if (ss.first >= 0) { auto n = insName(sendType[ss.first], ss.second); return n.isEmpty() ? n : juce::String(ss.first == 0 ? "SendA " : "SendB ") + n; }
    if (i < (int)masterParams().size()) return masterParams()[(size_t)i];
    if (i == 32) return "DlySpread";
    if (i == 33) return "DlyDrive";
    auto sc = insSlot(i, 4);
    if (sc.first < 0) return {};
    auto n = insName(mfxType[sc.first], sc.second);
    return n.isEmpty() ? n : "FX" + juce::String(sc.first + 1) + " " + n;
}
float TinyStudioProcessor::masterParamDefault(int i) const {
    auto ss = sendSlot(i);
    if (ss.first >= 0) return insDefault(sendType[ss.first], ss.second, false);
    if (i < 16 || i == 32 || i == 33) return masterDefault(i);
    auto sc = insSlot(i, 4);
    return sc.first < 0 ? .5f : insDefault(mfxType[sc.first], sc.second);
}
juce::String TinyStudioProcessor::formatMasterParam(int i, float v) const {
    auto ss = sendSlot(i);
    if (ss.first >= 0) return formatInsert(sendType[ss.first], ss.second, v);
    if (i < 16 || i == 32 || i == 33) return formatMaster(i, v);
    auto sc = insSlot(i, 4);
    return sc.first < 0 ? pct(v) : formatInsert(mfxType[sc.first], sc.second, v);
}
juce::String TinyStudioProcessor::destName(int d) const {
    if (d < 0) return "- none -";
    if (d < 1000) { int t = d / DEST_STRIDE, i = d % DEST_STRIDE; auto n = paramName(t, i); return "T" + juce::String(t + 1) + " " + (n.isEmpty() ? juce::String("(unused)") : n); }
    auto n = masterParamName(d - 1000);
    return "Master " + (n.isEmpty() ? juce::String("(unused)") : n);
}

void TinyStudioProcessor::selectPattern(int p) {
    p = juce::jlimit(0, kPatterns - 1, p);
    eng->queuedPattern.store(p);
    if (!eng->playing.load()) eng->curPattern.store(p);
    if (auto *prm = params.getParameter("pattern")) prm->setValueNotifyingHost(prm->convertTo0to1((float)p));
}

void TinyStudioProcessor::setMute(int t, bool m) {
    eng->tracks[t].mute.store(m);
    if (auto *prm = params.getParameter("mute" + juce::String(t + 1))) prm->setValueNotifyingHost(m ? 1.f : 0.f);
}

void TinyStudioProcessor::freePlay(bool on) {
    eng->post({on ? C_PLAY : C_STOP, 0, 0, 0, nullptr});
}

// ---------------------------------------------------------------- samples
bool TinyStudioProcessor::loadSample(int t, const juce::File &f, bool autoSlice) {
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(f));
    if (!r || r->lengthInSamples <= 0) return false;
    const int len = (int)juce::jmin<juce::int64>(r->lengthInSamples, (juce::int64)r->sampleRate * 600);   // 10 minutes max
    auto buf = std::make_shared<juce::AudioBuffer<float>>(2, len);
    r->read(buf.get(), 0, len, 0, true, true);
    if (r->numChannels == 1) buf->copyFrom(1, 0, *buf, 0, 0, len);
    auto *s = new Sample();
    s->sr = (float)r->sampleRate;
    s->L.assign(buf->getReadPointer(0), buf->getReadPointer(0) + len);
    s->R.assign(buf->getReadPointer(1), buf->getReadPointer(1) + len);
    eng->freeRetired();
    eng->post({C_SET_SAMPLE, t, 0, 0, s});
    extras[t].samplePath = f.getFullPathName();
    extras[t].preview = buf; extras[t].previewRate = r->sampleRate;
    if (autoSlice) { if (extras[t].machine == 9) sliceTransients(t, extras[t].sliceSens); else setSlices(t, {0}); }
    else setSlices(t, extras[t].slices);
    return true;
}

static bool isAudioFile(const juce::File &f) {
    return f.hasFileExtension("wav;aif;aiff;flac;mp3;ogg");
}

juce::Array<juce::File> TinyStudioProcessor::sampleSiblings(int t) const {
    juce::Array<juce::File> out;
    if (extras[t].samplePath.isEmpty()) return out;
    const juce::File dir = juce::File(extras[t].samplePath).getParentDirectory();
    if (!dir.isDirectory()) return out;
    for (const auto &e : juce::RangedDirectoryIterator(dir, false, "*", juce::File::findFiles))
        if (isAudioFile(e.getFile()) && !e.isHidden()) out.add(e.getFile());
    struct ByName { static int compareElements(const juce::File &a, const juce::File &b) { return a.getFileName().compareNatural(b.getFileName()); } } cmp;
    out.sort(cmp);
    return out;
}

bool TinyStudioProcessor::browseSample(int t, int dir) {
    auto files = sampleSiblings(t);
    if (files.isEmpty()) return false;
    int i = files.indexOf(juce::File(extras[t].samplePath));
    i = i < 0 ? 0 : ((i + dir) % files.size() + files.size()) % files.size();
    for (int tries = 0; tries < files.size(); ++tries) {   // skip files that won't open
        if (loadSample(t, files[i])) {
            const int m = extras[t].machine;
            if (auditionOnBrowse && !eng->playing.load() && (m == 9 || m == 20)) {
                eng->post({C_NOTE_ON, t, m == 9 ? 0 : 60, 0.9f, nullptr});
            }
            return true;
        }
        i = ((i + (dir < 0 ? -1 : 1)) % files.size() + files.size()) % files.size();
    }
    return false;
}

void TinyStudioProcessor::setSlices(int t, std::vector<int> s) {
    if (s.empty()) s.push_back(0);
    std::sort(s.begin(), s.end()); s.erase(std::unique(s.begin(), s.end()), s.end());
    if ((int)s.size() > 64) s.resize(64);
    extras[t].slices = s;
    SampleSlot &slot = eng->tracks[t].slot;
    for (size_t i = 0; i < s.size(); ++i) slot.sliceStart[i] = s[i];
    slot.sliceCount = juce::jmax(1, (int)s.size());
}

void TinyStudioProcessor::sliceEven(int t, int count) {
    auto p = extras[t].preview; if (!p) return;
    std::vector<int> s; const int fr = p->getNumSamples();
    for (int i = 0; i < count; ++i) s.push_back((int)((long long)i * fr / count));
    setSlices(t, s);
}

/** transient detection on the rise of log energy (port of the app's AudioLoader.transientSlices) */
void TinyStudioProcessor::sliceTransients(int t, float sensitivity) {
    auto p = extras[t].preview; if (!p) return;
    extras[t].sliceSens = sensitivity;
    const float *l = p->getReadPointer(0), *r = p->getReadPointer(1);
    const int hop = 256, win = 512, n = p->getNumSamples();
    const int nb = (n - win) / hop;
    if (nb < 4) { setSlices(t, {0}); return; }
    std::vector<float> dbF((size_t)nb), dbH((size_t)nb), flux((size_t)nb, 0.f);
    for (int b = 0; b < nb; ++b) {
        int s = b * hop; double ef = 0, eh = 0;
        float prev = s > 0 ? (l[s - 1] + r[s - 1]) * .5f : 0.f;
        for (int i = s; i < s + win; ++i) { float x = (l[i] + r[i]) * .5f, h = x - prev; prev = x; ef += x * x; eh += h * h; }
        dbF[(size_t)b] = (float)(10.0 * std::log10(ef / win + 1e-12));
        dbH[(size_t)b] = (float)(10.0 * std::log10(eh / win + 1e-12));
    }
    const float loudest = *std::max_element(dbF.begin(), dbF.end()), floorDb = loudest - 55.f;
    for (int b = 2; b < nb; ++b) {
        if (dbF[(size_t)b] < floorDb) continue;
        float rf = dbF[(size_t)b] - std::max(dbF[(size_t)b - 1], dbF[(size_t)b - 2]);
        float rh = dbH[(size_t)b] - std::max(dbH[(size_t)b - 1], dbH[(size_t)b - 2]);
        flux[(size_t)b] = std::max(0.f, rf) * .5f + std::max(0.f, rh);
    }
    const float delta = 14.f - juce::jlimit(0.f, 1.f, sensitivity) * 12.f;
    const int half = 20;
    std::vector<std::pair<int, float>> cand; std::vector<float> tmp;
    for (int b = 2; b < nb - 1; ++b) {
        float f = flux[(size_t)b];
        if (f <= 0 || f < flux[(size_t)b - 1] || f < flux[(size_t)b + 1]) continue;
        tmp.clear();
        for (int k = std::max(0, b - half); k <= std::min(nb - 1, b + half); ++k) tmp.push_back(flux[(size_t)k]);
        std::nth_element(tmp.begin(), tmp.begin() + (long)tmp.size() / 2, tmp.end());
        if (f > tmp[tmp.size() / 2] + delta) cand.push_back({b, f});
    }
    const int minGap = std::max(1, (int)(0.045 * extras[t].previewRate / hop));
    std::vector<std::pair<int, float>> byTime;
    for (auto &c : cand) {
        if (c.first < minGap) continue;
        if (!byTime.empty() && c.first - byTime.back().first < minGap) { if (c.second > byTime.back().second) byTime.back() = c; }
        else byTime.push_back(c);
    }
    if ((int)byTime.size() > 63) {
        std::sort(byTime.begin(), byTime.end(), [](auto &a, auto &b) { return a.second > b.second; });
        byTime.resize(63);
        std::sort(byTime.begin(), byTime.end());
    }
    std::vector<int> out{0};
    for (auto &c : byTime) {
        // move the onset to just before the attack, at a zero crossing
        int start = c.first * hop, end = std::min(n - 1, start + win);
        float pk = 0; for (int i = start; i < end; ++i) pk = std::max(pk, std::abs(l[i] + r[i]) * .5f);
        int at = start; for (int i = start; i < end; ++i) if (std::abs(l[i] + r[i]) * .5f > pk * .25f) { at = i; break; }
        at = std::max(0, at - 48);
        int i = at, lim = std::max(0, at - 192), res = at;
        while (i > lim) { float a = l[i] + r[i], b = l[i - 1] + r[i - 1]; if ((a >= 0) != (b >= 0)) { res = i; break; } --i; }
        out.push_back(res);
    }
    setSlices(t, out);
}

// ---------------------------------------------------------------- project
void TinyStudioProcessor::initProject() {
    Engine &e = *eng;
    e.playing.store(false);
    for (auto &P : e.patterns) for (int t = 0; t < kTracks; ++t) { P.length[t] = 16; P.res[t] = 0; for (auto &st : P.steps[t]) st = Step(); }
    for (int t = 0; t < kTracks; ++t) {
        Track &tr = e.tracks[t];
        for (int i = 0; i < kTrackParams; ++i) tr.base[i] = tr.active[i] = (i >= 48 && i <= 59) ? defs::paramDefault(0, i) : .5f;
        tr.base[TP_LEVEL] = tr.active[TP_LEVEL] = .75f; tr.base[TP_DLY] = tr.active[TP_DLY] = 0; tr.base[TP_REV] = tr.active[TP_REV] = 0;
        for (int k = 0; k < kModSlots; ++k) { tr.modSrc[k] = 0; tr.modDst[k] = -1; }
        tr.mute.store(false); tr.solo.store(false);
        tr.arpCfg.on.store(0); tr.arpCfg.mode.store(0); tr.arpCfg.rate.store(4); tr.arpCfg.oct.store(1); tr.arpCfg.gate.store(50);
        tr.arpCfg.ramp.store(50); tr.arpCfg.reps.store(1); tr.arpCfg.hold.store(0);
        e.route[t].store(0);
        extras[t] = TrackExtras();
        setMachine(t, t < 6 ? t : M_SYNTH, true);
        setInsert(t, 0, 0); setInsert(t, 1, 0);
    }
    for (int i = 0; i < kMasterParams; ++i) e.master[i] = masterDefault(i);
    for (int s = 0; s < 4; ++s) setMasterFx(s, 0);
    defaultSends();
    for (auto &L : e.lfos) { L.wave = 0; L.rate = .4f; L.sync = true; L.retrig = false; for (int d = 0; d < 3; ++d) { L.dest[d] = -1; L.depth[d] = 0; } }
    e.songLen.store(0); e.songMode.store(false); e.songLoop.store(true);
    for (auto &f : e.fxOn) f.store(false);
    // a simple starter beat so there's something to hear
    auto &P = e.patterns[0];
    for (int i = 0; i < 16; i += 4) P.steps[0][i].on = 1;
    P.steps[1][4].on = 1; P.steps[1][12].on = 1;
    for (int i = 0; i < 16; i += 2) { P.steps[2][i].on = 1; P.steps[2][i].prob = 70; }
    for (int i = 1; i < 16; i += 2) { P.steps[2][i].on = 1; P.steps[2][i].prob = 25; P.steps[2][i].vel = 70; }
    projectName = "untitled";
    e.queuedPattern.store(0); e.curPattern.store(0);
    if (auto *prm = params.getParameter("pattern")) prm->setValueNotifyingHost(0.f);
}

static juce::var arr(std::initializer_list<juce::var> l) { juce::Array<juce::var> a; for (auto &v : l) a.add(v); return a; }

juce::var TinyStudioProcessor::toJson() const {
    using juce::var; using juce::DynamicObject;
    const Engine &e = *eng;
    auto *o = new DynamicObject();
    o->setProperty("format", "tinystudio-1");
    o->setProperty("name", projectName);
    o->setProperty("bpm", (double)e.bpm.load());
    o->setProperty("swing", (double)e.swing.load());
    { juce::Array<var> m; for (int i = 0; i < kMasterParams; ++i) m.add((double)e.master[i]); o->setProperty("master", m); }
    juce::Array<var> ta;
    for (int t = 0; t < kTracks; ++t) {
        const Track &tr = e.tracks[t]; const auto &x = extras[t];
        auto *j = new DynamicObject();
        j->setProperty("machine", x.machine);
        j->setProperty("mute", tr.mute.load()); j->setProperty("solo", tr.solo.load());
        { juce::Array<juce::var> a; for (int s = 0; s < 2; ++s) a.add(fxName(x.insType[s])); j->setProperty("insFx", a); }
        juce::Array<var> pa; for (int i = 0; i < kTrackParams; ++i) pa.add((double)tr.base[i]); j->setProperty("params", pa);
        if (x.samplePath.isNotEmpty()) { j->setProperty("samplePath", x.samplePath); j->setProperty("sampleName", juce::File(x.samplePath).getFileName()); }
        juce::Array<var> sl; for (int s : x.slices) sl.add(s); j->setProperty("slices", sl);
        j->setProperty("sliceSens", (double)x.sliceSens);
        juce::Array<var> ms, md; for (int k = 0; k < kModSlots; ++k) { ms.add(tr.modSrc[k]); md.add(tr.modDst[k]); }
        j->setProperty("modSrc", ms); j->setProperty("modDst", md);
        auto *a = new DynamicObject();
        a->setProperty("on", tr.arpCfg.on.load() != 0); a->setProperty("mode", tr.arpCfg.mode.load()); a->setProperty("rate", tr.arpCfg.rate.load());
        a->setProperty("oct", tr.arpCfg.oct.load()); a->setProperty("gate", tr.arpCfg.gate.load()); a->setProperty("ramp", tr.arpCfg.ramp.load());
        a->setProperty("reps", tr.arpCfg.reps.load()); a->setProperty("hold", tr.arpCfg.hold.load() != 0);
        j->setProperty("arp", var(a));
        j->setProperty("route", e.route[t].load());
        ta.add(var(j));
    }
    o->setProperty("tracks", ta);
    juce::Array<var> pats;
    for (int p = 0; p < kPatterns; ++p) {
        const Pattern &P = e.patterns[p];
        auto *j = new DynamicObject();
        juce::Array<var> len, res; for (int t = 0; t < kTracks; ++t) { len.add((int)P.length[t]); res.add((int)P.res[t]); }
        j->setProperty("len", len); j->setProperty("res", res);
        juce::Array<var> sa;
        for (int t = 0; t < kTracks; ++t) for (int i = 0; i < kMaxSteps; ++i) {
            const Step &s = P.steps[t][i];
            bool hasLock = false; for (float l : s.lock) hasLock |= l >= 0.f;
            const bool def = !s.on && s.vel == 100 && s.prob == 100 && s.cond == 0 && s.ratchet == 1 && s.chord == 0 && s.note == 60 && s.micro == 0 &&
                             s.len == 1.f && !hasLock && s.extra[0] < 0 && s.extra[1] < 0 && s.extra[2] < 0 && s.lprob == 100 && s.lcond == 0 && s.lflags == 0 &&
                             s.vrand == 0 && s.nrand == 0;
            if (def) continue;
            auto *sj = new DynamicObject();
            sj->setProperty("t", t); sj->setProperty("i", i); sj->setProperty("on", s.on != 0); sj->setProperty("vel", (int)s.vel);
            sj->setProperty("prob", (int)s.prob); sj->setProperty("cond", (int)s.cond); sj->setProperty("rat", (int)s.ratchet);
            sj->setProperty("chord", (int)s.chord); sj->setProperty("note", (int)s.note); sj->setProperty("micro", (int)s.micro);
            sj->setProperty("len", (double)s.len);
            if (s.lprob != 100) sj->setProperty("lprob", (int)s.lprob);
            if (s.lcond != 0) sj->setProperty("lcond", (int)s.lcond);
            if (s.lflags != 0) sj->setProperty("lflags", (int)s.lflags);
            if (s.vrand != 0) sj->setProperty("vr", (int)s.vrand);
            if (s.nrand != 0) sj->setProperty("nr", (int)s.nrand);
            if (s.extra[0] >= 0 || s.extra[1] >= 0 || s.extra[2] >= 0) sj->setProperty("ex", arr({(int)s.extra[0], (int)s.extra[1], (int)s.extra[2]}));
            if (hasLock) { juce::Array<var> la; for (int k = 0; k < kTrackParams; ++k) if (s.lock[k] >= 0.f) la.add(arr({k, (double)s.lock[k]})); sj->setProperty("locks", la); }
            sa.add(var(sj));
        }
        j->setProperty("steps", sa);
        pats.add(var(j));
    }
    o->setProperty("patterns", pats);
    juce::Array<var> song; for (int r = 0; r < e.songLen.load(); ++r) song.add(arr({(int)e.songPat[r], (int)e.songRep[r]}));
    o->setProperty("song", song); o->setProperty("songMode", e.songMode.load()); o->setProperty("songLoop", e.songLoop.load());
    juce::Array<var> la;
    for (const auto &L : e.lfos) {
        auto *j = new DynamicObject();
        j->setProperty("wave", L.wave); j->setProperty("rate", (double)L.rate); j->setProperty("sync", L.sync); j->setProperty("retrig", L.retrig);
        j->setProperty("dest", arr({L.dest[0], L.dest[1], L.dest[2]})); j->setProperty("depth", arr({(double)L.depth[0], (double)L.depth[1], (double)L.depth[2]}));
        la.add(var(j));
    }
    o->setProperty("lfos", la);
    o->setProperty("destStride", DEST_STRIDE);
    { juce::Array<juce::var> a; for (int s = 0; s < 4; ++s) a.add(fxName(mfxType[s])); o->setProperty("mfxFx", a); }
    { juce::Array<juce::var> a; for (int s = 0; s < 2; ++s) a.add(fxName(sendType[s])); o->setProperty("sendFx", a); }
    o->setProperty("masterVer", 2);
    auto *pl = new DynamicObject();
    pl->setProperty("followHost", followHost.load()); pl->setProperty("midiOut", midiOut.load()); pl->setProperty("selTrack", uiStepTrack.load());
    o->setProperty("plugin", var(pl));
    return var(o);
}

void TinyStudioProcessor::fromJson(const juce::var &o) {
    Engine &e = *eng;
    const float patParam = params.getParameter("pattern")->getValue();   // host state was restored first: keep its pattern
    initProject();
    params.getParameter("pattern")->setValueNotifyingHost(patParam);
    {
        const int p = juce::jlimit(0, kPatterns - 1, (int)params.getRawParameterValue("pattern")->load());
        e.queuedPattern.store(p); e.curPattern.store(p);
    }
    for (auto &P : e.patterns) for (int t = 0; t < kTracks; ++t) for (auto &st : P.steps[t]) st = Step();
    auto num = [](const juce::var &v, double d) { return v.isVoid() || v.isUndefined() ? d : (double)v; };
    projectName = o.getProperty("name", "untitled").toString();
    e.bpm.store((float)num(o["bpm"], 120));
    if (auto *prm = params.getParameter("swing")) prm->setValueNotifyingHost(prm->convertTo0to1((float)juce::jlimit(50.0, 75.0, num(o["swing"], 50))));
    if (auto *m = o["master"].getArray()) for (int i = 0; i < juce::jmin(m->size(), kMasterParams); ++i) e.master[i] = (float)(double)(*m)[i];
    if ((int)num(o["masterVer"], 1) < 2) for (int i = 9; i < kMasterParams; ++i) e.master[i] = masterDefault(i);
    for (int s = 0; s < 4; ++s) setMasterFx(s, 0, false);
    if (auto *m = o["mfxFx"].getArray()) for (int s = 0; s < juce::jmin(4, m->size()); ++s) setMasterFx(s, fxByName((*m)[s]), false);
    if (auto *m = o["sendFx"].getArray()) { for (int s = 0; s < juce::jmin(2, m->size()); ++s) setSendFx(s, fxByName((*m)[s]), false); }
    else defaultSends();   // older projects: their delay/reverb settings don't fit the new sends
    const int stride = (int)num(o["destStride"], 16);
    if (auto *ta = o["tracks"].getArray()) {
        for (int t = 0; t < juce::jmin(ta->size(), kTracks); ++t) {
            const auto &j = (*ta)[t];
            Track &tr = e.tracks[t];
            setMachine(t, juce::jlimit(0, M_COUNT - 1, (int)num(j["machine"], 0)), false);
            tr.mute.store((bool)j.getProperty("mute", false)); tr.solo.store((bool)j.getProperty("solo", false));
            if (auto *p = params.getParameter("mute" + juce::String(t + 1))) p->setValueNotifyingHost(tr.mute.load() ? 1.f : 0.f);
            for (int s = 0; s < 2; ++s) setInsert(t, s, 0, false);
            if (auto *ins = j["insFx"].getArray()) for (int s = 0; s < juce::jmin(2, ins->size()); ++s) setInsert(t, s, fxByName((*ins)[s]), false);
            if (auto *pa = j["params"].getArray()) for (int i = 0; i < juce::jmin(pa->size(), kTrackParams); ++i) setParam(t, i, (float)(double)(*pa)[i]);
            if (auto *ms = j["modSrc"].getArray()) for (int k = 0; k < juce::jmin(kModSlots, ms->size()); ++k) tr.modSrc[k] = juce::jlimit(0, MS_COUNT - 1, (int)(*ms)[k]);
            if (auto *md = j["modDst"].getArray()) for (int k = 0; k < juce::jmin(kModSlots, md->size()); ++k) tr.modDst[k] = juce::jlimit(-1, kModDestMax - 1, (int)(*md)[k]);
            if (auto *a = j["arp"].getDynamicObject()) {
                tr.arpCfg.on.store((bool)a->getProperty("on") ? 1 : 0); tr.arpCfg.mode.store(juce::jlimit(0, arp::MODE_COUNT - 1, (int)a->getProperty("mode")));
                tr.arpCfg.rate.store(juce::jlimit(0, arp::kRateCount - 1, (int)a->getProperty("rate"))); tr.arpCfg.oct.store(juce::jlimit(1, 4, (int)a->getProperty("oct")));
                tr.arpCfg.gate.store(juce::jlimit(5, 100, (int)a->getProperty("gate"))); tr.arpCfg.ramp.store(juce::jlimit(0, 100, (int)a->getProperty("ramp")));
                tr.arpCfg.reps.store(juce::jlimit(1, 8, (int)a->getProperty("reps"))); tr.arpCfg.hold.store((bool)a->getProperty("hold") ? 1 : 0);
            }
            e.route[t].store(juce::jlimit(0, 1, (int)num(j["route"], 0)));
            std::vector<int> sl; if (auto *s = j["slices"].getArray()) for (auto &v : *s) sl.push_back((int)v);
            extras[t].slices = sl.empty() ? std::vector<int>{0} : sl;
            extras[t].sliceSens = (float)num(j["sliceSens"], .6);
            const juce::String path = j["samplePath"].toString();
            if (path.isNotEmpty()) {
                extras[t].samplePath = path;
                juce::File f(path);
                if (f.existsAsFile()) loadSample(t, f, false);
            }
            setSlices(t, extras[t].slices);
        }
    }
    if (auto *pa = o["patterns"].getArray()) {
        for (int p = 0; p < juce::jmin(pa->size(), kPatterns); ++p) {
            const auto &j = (*pa)[p]; Pattern &P = e.patterns[p];
            if (auto *l = j["len"].getArray()) for (int t = 0; t < juce::jmin(kTracks, l->size()); ++t) P.length[t] = (uint8_t)juce::jlimit(1, kMaxSteps, (int)(*l)[t]);
            if (auto *r = j["res"].getArray()) for (int t = 0; t < juce::jmin(kTracks, r->size()); ++t) P.res[t] = (uint8_t)juce::jlimit(0, 2, (int)(*r)[t]);
            if (auto *sa = j["steps"].getArray()) for (auto &sj : *sa) {
                const int t = (int)sj["t"], i = (int)sj["i"];
                if (t < 0 || t >= kTracks || i < 0 || i >= kMaxSteps) continue;
                Step &s = P.steps[t][i];
                s.on = (bool)sj["on"] ? 1 : 0; s.vel = (uint8_t)juce::jlimit(1, 127, (int)num(sj["vel"], 100));
                s.prob = (uint8_t)juce::jlimit(0, 100, (int)num(sj["prob"], 100)); s.cond = (uint8_t)juce::jlimit(0, kCondCount - 1, (int)num(sj["cond"], 0));
                s.ratchet = (uint8_t)juce::jlimit(1, 8, (int)num(sj["rat"], 1)); s.chord = (uint8_t)juce::jlimit(0, 8, (int)num(sj["chord"], 0));
                s.note = (uint8_t)juce::jlimit(0, 127, (int)num(sj["note"], 60)); s.micro = (int8_t)juce::jlimit(-12, 12, (int)num(sj["micro"], 0));
                s.len = (float)juce::jlimit(0.25, 64.0, num(sj["len"], 1));
                s.lprob = (uint8_t)juce::jlimit(0, 100, (int)num(sj["lprob"], 100)); s.lcond = (uint8_t)juce::jlimit(0, kCondCount - 1, (int)num(sj["lcond"], 0));
                s.lflags = (uint8_t)((int)num(sj["lflags"], 0) & 3);
                s.vrand = (uint8_t)juce::jlimit(0, 127, (int)num(sj["vr"], 0)); s.nrand = (uint8_t)juce::jlimit(0, 24, (int)num(sj["nr"], 0));
                if (auto *ex = sj["ex"].getArray()) for (int k = 0; k < juce::jmin(3, ex->size()); ++k) s.extra[k] = (int8_t)juce::jlimit(-1, 127, (int)(*ex)[k]);
                if (auto *la = sj["locks"].getArray()) for (auto &lk : *la) {
                    if (auto *pr = lk.getArray(); pr && pr->size() >= 2) { int k = (int)(*pr)[0]; if (k >= 0 && k < kTrackParams) s.lock[k] = (float)(double)(*pr)[1]; }
                }
            }
        }
    }
    if (auto *sa = o["song"].getArray()) {
        int n = juce::jmin(sa->size(), Engine::kSongRows);
        for (int r = 0; r < n; ++r) if (auto *row = (*sa)[r].getArray(); row && row->size() >= 2) {
            e.songPat[r] = (uint8_t)juce::jlimit(0, kPatterns - 1, (int)(*row)[0]); e.songRep[r] = (uint8_t)juce::jlimit(1, 64, (int)(*row)[1]);
        }
        e.songLen.store(n);
    }
    e.songMode.store(false);   // the plugin arranges with Reaper (or the automatable Pattern parameter), not song mode
    e.songLoop.store((bool)o.getProperty("songLoop", true));
    if (auto *la = o["lfos"].getArray()) {
        for (int k = 0; k < juce::jmin(kLfos, la->size()); ++k) {
            const auto &j = (*la)[k]; Lfo &L = e.lfos[k];
            L.wave = juce::jlimit(0, 6, (int)num(j["wave"], 0)); L.rate = (float)num(j["rate"], .4); L.sync = (bool)j.getProperty("sync", true); L.retrig = (bool)j.getProperty("retrig", false);
            auto *d = j["dest"].getArray(); auto *dp = j["depth"].getArray();
            for (int s = 0; s < 3; ++s) {
                int dest = d && s < d->size() ? (int)(*d)[s] : -1;
                if (dest >= 0 && dest < 1000 && stride != DEST_STRIDE) dest = (dest / stride) * DEST_STRIDE + dest % stride;   // older app projects
                L.dest[s] = dest; L.depth[s] = dp && s < dp->size() ? (float)(double)(*dp)[s] : 0.f;
            }
        }
    }
    if (auto *pl = o["plugin"].getDynamicObject()) {
        followHost.store((bool)pl->getProperty("followHost"));
        midiOut.store((bool)pl->getProperty("midiOut"));
        uiStepTrack.store(juce::jlimit(0, kTracks - 1, (int)pl->getProperty("selTrack")));
    }
}

void TinyStudioProcessor::getStateInformation(juce::MemoryBlock &destData) {
    juce::XmlElement root("TinyStudio");
    root.setAttribute("version", 1);
    root.setAttribute("project", juce::JSON::toString(toJson(), true));
    if (auto x = params.copyState().createXml()) root.addChildElement(x.release());
    copyXmlToBinary(root, destData);
}

void TinyStudioProcessor::setStateInformation(const void *data, int sizeInBytes) {
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName("TinyStudio")) return;
    if (auto *p = xml->getChildByName(params.state.getType())) params.replaceState(juce::ValueTree::fromXml(*p));
    auto v = juce::JSON::parse(xml->getStringAttribute("project"));
    if (v.isObject()) fromJson(v);
    lastPatternParam = -1;
}

bool TinyStudioProcessor::importProjectFile(const juce::File &f, juce::String &err) {
    auto v = juce::JSON::parse(f.loadFileAsString());
    if (!v.isObject() || !v["format"].toString().startsWith("tinystudio")) { err = "That file isn't a TinyStudio project."; return false; }
    fromJson(v);
    if (projectName == "untitled" || projectName.isEmpty()) projectName = f.getFileNameWithoutExtension();
    return true;
}

bool TinyStudioProcessor::exportProjectFile(const juce::File &f) {
    return f.replaceWithText(juce::JSON::toString(toJson()));
}

// ---------------------------------------------------------------- default project for new instances
juce::File TinyStudioProcessor::defaultFile() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("TinyStudio").getChildFile("default-project.tinystudio");
}
bool TinyStudioProcessor::hasDefault() { return defaultFile().existsAsFile(); }

bool TinyStudioProcessor::saveAsDefault() {
    juce::MemoryBlock mb; getStateInformation(mb);
    auto f = defaultFile();
    if (!f.getParentDirectory().createDirectory()) return false;
    return f.replaceWithData(mb.getData(), mb.getSize());
}

bool TinyStudioProcessor::clearDefault() { return defaultFile().deleteFile(); }

void TinyStudioProcessor::newProject() {
    juce::MemoryBlock mb;
    if (hasDefault() && defaultFile().loadFileAsData(mb) && mb.getSize() > 0) {
        if (auto xml = getXmlFromBinary(mb.getData(), (int)mb.getSize()); xml && xml->hasTagName("TinyStudio")) {
            setStateInformation(mb.getData(), (int)mb.getSize());
            return;
        }
    }
    initProject();
    for (auto *prm : getParameters())
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(prm)) rp->setValueNotifyingHost(rp->getDefaultValue());
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new TinyStudioProcessor(); }

void TinyStudioProcessor::defaultSends() {
    setSendFx(0, awfx::find("TapeDelay2"), true);
    setSendFx(1, awfx::find("Galactic"), true);
    eng->master[kSendParams[0][0]] = .45f; eng->master[kSendParams[0][1]] = .4f; eng->master[kSendParams[0][4]] = .2f;
    eng->master[kSendParams[1][3]] = .7f;
}
