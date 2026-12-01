// TinyStudio - Surge XT engine (implementation). See surgext.h.
#ifdef TS_WITH_SURGE
#include "surgext.h"
#include "SurgeSynthesizer.h"
#include "SurgeStorage.h"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <unordered_map>

static std::string gDataPath;
static std::atomic<float> gTempo{120.f};
void surgeSetTempo(float bpm) { gTempo.store(bpm, std::memory_order_relaxed); }

void surgeSetPaths(const std::string &dataPath, const std::string &home) {
    // Surge looks for its user folder under $HOME/Documents (Linux rules), which Android doesn't set
    setenv("HOME", home.c_str(), 1);
    setenv("XDG_DOCUMENTS_DIR", home.c_str(), 1);
    gDataPath = dataPath;
}

namespace {
inline float clamp01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }

class SurgeXT : public Machine {
    struct Layer : SurgeSynthesizer::PluginLayer {
        void surgeParameterUpdated(const SurgeSynthesizer::ID &, float) override {}
        void surgeMacroUpdated(long, float) override {}
    };
    Layer layer;
    int pos = BLOCK_SIZE;
    struct Gate { int note = -1; float left = -1.f; };
    Gate gates[32];
    static constexpr int kTracked = 19;
    static constexpr int kIdx[kTracked] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 24, 25, 26, 27, 28, 29, 30};
    static constexpr float kSpan[kTracked] = {1, 1, 1, 1, 1, 1, 1, 1, .35f, .5f, .4f, .4f, .4f, .5f, .4f, .4f, .25f, .4f, .5f};
    float orig[kTracked][2] = {};    // the patch's own values (per scene; macros use [0])
    float lastK[kTracked];
    int seenPatch = -2;
    float lastSlot[kSurgeSlots];
    bool resyncSlots = true;
    int origFx = 0;
public:
    int slotId[kSurgeSlots];
    std::atomic<int> fxMode{-1};
    SurgeSynthesizer *syn = nullptr;
    std::atomic<int> patchGen{0};      // bumps when a patch has finished loading

    explicit SurgeXT(float sampleRate) {
        sr = sampleRate;
        syn = new SurgeSynthesizer(&layer, gDataPath);
        syn->setSamplerate(sampleRate);
        syn->time_data.tempo = 120;
        for (float &k : lastK) k = -1.f;
        for (int k = 0; k < kSurgeSlots; ++k) { slotId[k] = -1; lastSlot[k] = -1.f; }
    }
    ~SurgeXT() override { delete syn; }
    bool isSurge() const override { return true; }

    void loadPatch(int id) {
        if (id >= 0 && id < (int)syn->storage.patch_list.size()) syn->patchid_queue = id;   // Surge loads it on its own thread
    }

    Parameter *sceneParam(int k, int sc) {
        auto &s = syn->storage.getPatch().scene[sc];
        switch (kIdx[k]) {
            case 8: return &s.filterunit[0].cutoff;
            case 9: return &s.filterunit[0].resonance;
            case 10: return &s.adsr[0].a;
            case 11: return &s.adsr[0].r;
            case 24: return &s.adsr[0].d;
            case 25: return &s.adsr[0].s;
            case 26: return &s.filterunit[0].envmod;
            case 27: return &s.adsr[1].d;
            case 28: return &s.pitch;
            case 29: return &s.volume;
            case 30: return &s.width;
        }
        return nullptr;
    }

    void captureOriginals() {
        for (int k = 0; k < kTracked; ++k) {
            if (k < 8) orig[k][0] = syn->getMacroParameter01(k);
            else for (int sc = 0; sc < 2; ++sc) orig[k][sc] = sceneParam(k, sc)->get_value_f01();
            lastK[k] = -1.f;
        }
        origFx = syn->storage.getPatch().fx_bypass.val.i;
        resyncSlots = true;   // a new patch: keep its values; the UI then re-reads them into the slots
    }

    void applySlots(const float *p) {
        auto &pp = syn->storage.getPatch().param_ptr;
        for (int k = 0; k < kSurgeSlots; ++k) {
            const float kv = p[surgeSlotParam(k)];
            if (resyncSlots) { lastSlot[k] = kv; continue; }
            const int id = slotId[k];
            if (id < 0 || kv == lastSlot[k]) continue;
            if (id >= 1000000) { lastSlot[k] = kv; setModKnob(id, kv); continue; }
            if (id >= (int)pp.size()) continue;
            lastSlot[k] = kv;
            syn->setParameter01(syn->idForParameter(pp[id]), clamp01(kv), false, false);
        }
        resyncSlots = false;
        const int fm = fxMode.load(std::memory_order_relaxed);
        auto &fb = syn->storage.getPatch().fx_bypass.val.i;
        const int want = fm < 0 ? origFx : fm;
        if (fb != want) fb = want;
    }
    void slotAssigned(int k) { lastSlot[k] = -1.f; }

    static void decodeMod(int id, int &ptag, int &src, int &sc, int &idx) {
        int v = id - 1000000; idx = v % 8; v /= 8; sc = v % 4; v /= 4; src = v % 64; ptag = v / 64;
    }
    // knob 0..1 (0.5 = none) -> Surge depth; never exactly 0, which would delete the routing
    void setModKnob(int ptag, int src, int sc, int idx, float kv) {
        auto &pp = syn->storage.getPatch().param_ptr;
        if (ptag < 0 || ptag >= (int)pp.size() || src <= 0 || src >= n_modsources) return;
        float d = (clamp01(kv) - .5f) * 2.f;
        if (std::fabs(d) < .001f) d = d < 0.f ? -.001f : .001f;
        syn->setModDepth01(ptag, (modsources)src, sc, idx, d);
    }
    void setModKnob(int id, float kv) { int pt, sr, sc, ix; decodeMod(id, pt, sr, sc, ix); setModKnob(pt, sr, sc, ix, kv); }
    float getModKnob(int id) {
        int pt, sr, sc, ix; decodeMod(id, pt, sr, sc, ix);
        auto &pp = syn->storage.getPatch().param_ptr;
        if (pt < 0 || pt >= (int)pp.size() || sr <= 0 || sr >= n_modsources) return .5f;
        return clamp01(syn->getModDepth01(pt, (modsources)sr, sc, ix) * .5f + .5f);
    }

    // the track's knobs are offsets around the patch's own values; only applied when they change
    void applyKnobs(const float *p) {
        for (int k = 0; k < kTracked; ++k) {
            const float kv = p[kIdx[k]];
            if (kv == lastK[k]) continue;
            lastK[k] = kv;
            const float off = (kv - 0.5f) * 2.f * kSpan[k];
            if (k < 8) syn->setMacroParameter01(k, clamp01(orig[k][0] + off));
            else for (int sc = 0; sc < 2; ++sc) sceneParam(k, sc)->set_value_f01(clamp01(orig[k][sc] + off));
        }
    }

    // an edit from the SURGE page: if it's a tracked param it becomes the new "patch value"
    void noteDeepEdit(Parameter *pp) {
        for (int k = 8; k < kTracked; ++k)
            for (int sc = 0; sc < 2; ++sc)
                if (sceneParam(k, sc) == pp) { orig[k][sc] = pp->get_value_f01(); lastK[k] = -1.f; }
    }

    void trigger(const TrigParams &t) override {
        static constexpr int kChords[9][4] = {
            {0, -99, -99, -99}, {0, 4, 7, -99}, {0, 3, 7, -99}, {0, 4, 7, 11}, {0, 3, 7, 10},
            {0, 5, 7, -99}, {0, 7, -99, -99}, {0, 12, -99, -99}, {0, 4, 7, 10}};
        const char vel = (char)std::clamp((int)(t.vel * 127.f), 1, 127);
        auto start = [&](int note) {
            note = std::clamp(note, 0, 127);
            syn->playNote(0, (char)note, vel, 0);
            for (auto &g : gates) if (g.note < 0 || g.note == note) { g.note = note; g.left = t.gateSamples; break; }
        };
        const int c = std::clamp(t.chord, 0, 8);
        for (int k = 0; k < 4; ++k) { const int iv = kChords[c][k]; if (iv >= -12) start(t.note + iv); }
        for (int k = 1; k < t.nnotes; ++k) if (t.notes[k] >= 0) start(t.notes[k]);
    }
    void noteOff(int note) override {
        for (auto &g : gates) if (g.note == note && g.left < 0) { syn->releaseNote(0, (char)note, 0); g.note = -1; }
    }
    void allOff() override {
        syn->allNotesOff();
        for (auto &g : gates) g.note = -1;
    }
    void render(float *l, float *r, int n, const float *p) override {
        for (int i = 0; i < n; ++i) {
            if (pos >= BLOCK_SIZE) {
                if (!syn->halt_engine && syn->patchid_queue < 0 && (syn->patchid != seenPatch || syn->patchChanged)) {
                    seenPatch = syn->patchid; syn->patchChanged = false;
                    captureOriginals();
                    patchGen.fetch_add(1, std::memory_order_relaxed);
                }
                applyKnobs(p);
                applySlots(p);
                for (auto &g : gates) {
                    if (g.note < 0 || g.left < 0.f) continue;
                    g.left -= BLOCK_SIZE;
                    if (g.left < 0.f) { syn->releaseNote(0, (char)g.note, 0); g.note = -1; }
                }
                const float bpm = gTempo.load(std::memory_order_relaxed);
                syn->time_data.tempo = bpm;
                syn->time_data.ppqPos += BLOCK_SIZE * bpm / (60.0 * sr);
                syn->process();
                pos = 0;
            }
            l[i] += syn->output[0][pos];
            r[i] += syn->output[1][pos];
            ++pos;
        }
    }
};
constexpr int SurgeXT::kIdx[SurgeXT::kTracked];
constexpr float SurgeXT::kSpan[SurgeXT::kTracked];

SurgeXT *sx(Machine *m) { return static_cast<SurgeXT *>(m); }
std::string clean(std::string s) { for (auto &ch : s) if (ch == '\t' || ch == '\n' || ch == '\r') ch = ' '; return s; }
}  // namespace

Machine *makeSurgeXT(float sampleRate) {
    if (gDataPath.empty()) return nullptr;
    return new SurgeXT(sampleRate);
}

void surgeQueuePatch(Machine *m, int id) { sx(m)->loadPatch(id); }

void surgeState(Machine *m, int out[3]) {
    auto *x = sx(m);
    out[0] = x->syn->patchid;
    out[1] = x->patchGen.load(std::memory_order_relaxed);
    out[2] = (x->syn->halt_engine || x->syn->patchid_queue >= 0) ? 1 : 0;
}

std::vector<std::string> surgePatches(Machine *m) {
    std::vector<std::string> v;
    auto &st = sx(m)->syn->storage;
    v.reserve(st.patch_list.size());
    for (auto &p : st.patch_list) {
        std::string cat = (p.category >= 0 && p.category < (int)st.patch_category.size()) ? st.patch_category[p.category].name : "";
        v.push_back(clean(cat) + "\t" + clean(p.name) + "\t" + clean(p.path.string()));
    }
    return v;
}

std::vector<std::string> surgeMacroNames(Machine *m) {
    std::vector<std::string> v;
    for (int k = 0; k < 8; ++k) v.push_back(clean(sx(m)->syn->storage.getPatch().CustomControllerLabel[k]));
    return v;
}

std::vector<std::string> surgeParams(Machine *m, int group, int scene) {
    std::vector<std::string> v;
    for (auto *p : sx(m)->syn->storage.getPatch().param_ptr) {
        if (!p || p->ctrlgroup != group || p->ctrltype == ct_none) continue;
        if (group != cg_GLOBAL && group != cg_FX && p->scene != scene) continue;
        v.push_back(std::to_string(p->id) + "\t" + clean(p->get_full_name()) + "\t" + std::to_string(p->get_value_f01()) + "\t" +
                    clean(p->get_display()) + "\t" + (p->is_bipolar() ? "1" : "0") + "\t" + clean(p->get_name()));
    }
    return v;
}

float surgeGetParam(Machine *m, int id) {
    if (id >= 1000000) return sx(m)->getModKnob(id);
    auto &pp = sx(m)->syn->storage.getPatch().param_ptr;
    return (id >= 0 && id < (int)pp.size() && pp[id]) ? pp[id]->get_value_f01() : 0.f;
}
void surgeSetSlot(Machine *m, int k, int paramId) {
    if (k < 0 || k >= kSurgeSlots) return;
    sx(m)->slotId[k] = paramId;
    sx(m)->slotAssigned(k);
}
void surgeSetFxMode(Machine *m, int mode) { sx(m)->fxMode.store(std::clamp(mode, -1, 3)); }

std::vector<std::string> surgeMods(Machine *m) {
    std::vector<std::string> v;
    auto *syn = sx(m)->syn;
    auto &patch = syn->storage.getPatch();
    auto line = [&](int ptag, const ModulationRouting &r, int sc) {
        if (ptag < 0 || ptag >= (int)patch.param_ptr.size() || !patch.param_ptr[ptag]) return;
        if (r.source_id <= 0 || r.source_id >= n_modsources) return;
        auto *p = patch.param_ptr[ptag];
        std::string src = modsource_names[r.source_id];
        if (syn->isModulatorDistinctPerScene((modsources)r.source_id)) src = std::string(sc == 0 ? "A " : "B ") + src;
        if (r.source_index > 0) src += " out " + std::to_string(r.source_index + 1);
        const float knob = clamp01(syn->getModDepth01(ptag, (modsources)r.source_id, sc, r.source_index) * .5f + .5f);
        v.push_back(std::to_string(ptag) + "\t" + std::to_string(r.source_id) + "\t" + std::to_string(sc) + "\t" + std::to_string(r.source_index) + "\t" +
                    std::to_string(knob) + "\t" + clean(src) + "\t" + clean(p->get_full_name()) + "\t" + std::to_string(p->scene));
    };
    syn->storage.modRoutingMutex.lock();
    for (int sc = 0; sc < 2; ++sc) {
        std::unordered_map<int, int> byId;   // param_id_in_scene -> ptag
        for (auto *p : patch.param_ptr) if (p && p->scene == sc + 1) byId[p->param_id_in_scene] = p->id;
        for (auto *list : {&patch.scene[sc].modulation_scene, &patch.scene[sc].modulation_voice})
            for (auto &r : *list) { auto it = byId.find(r.destination_id); if (it != byId.end()) line(it->second, r, sc); }
    }
    for (auto &r : patch.modulation_global) line(r.destination_id, r, std::max(0, r.source_scene));
    syn->storage.modRoutingMutex.unlock();
    return v;
}

std::vector<std::string> surgeModSources(Machine *) {
    std::vector<std::string> v;
    for (int k = 0; k < n_modsources; ++k) {
        const int ms = modsource_display_order[k];
        if (ms <= ms_original || ms >= n_modsources) continue;
        v.push_back(std::to_string(ms) + "\t" + modsource_names[ms]);
    }
    return v;
}

std::vector<std::string> surgeModTargets(Machine *m, int source, int scene) {
    static const char *groupNames[] = {"Global", "", "Oscillators", "Mix", "Filters", "Envelopes", "LFOs", "FX"};
    std::vector<std::string> v;
    auto *syn = sx(m)->syn;
    if (source <= 0 || source >= n_modsources) return v;
    for (auto *p : syn->storage.getPatch().param_ptr) {
        if (!p || p->ctrltype == ct_none || (p->scene != 0 && p->scene != scene)) continue;
        if (!syn->isValidModulation(p->id, (modsources)source)) continue;
        const int g = std::clamp((int)p->ctrlgroup, 0, 7);
        v.push_back(std::to_string(p->id) + "\t" + groupNames[g] + "\t" + clean(p->get_full_name()));
    }
    return v;
}

void surgeSetMod(Machine *m, int ptag, int source, int sourceScene, int index, float knob) { sx(m)->setModKnob(ptag, source, sourceScene, index, knob); }
void surgeClearMod(Machine *m, int ptag, int source, int sourceScene, int index) {
    auto *syn = sx(m)->syn;
    if (source <= 0 || source >= n_modsources || ptag < 0 || ptag >= (int)syn->storage.getPatch().param_ptr.size()) return;
    syn->clearModulation(ptag, (modsources)source, sourceScene, index, true);
}

void surgeSetParam(Machine *m, int id, float v) {
    auto *x = sx(m);
    auto &pp = x->syn->storage.getPatch().param_ptr;
    if (id < 0 || id >= (int)pp.size() || !pp[id]) return;
    x->syn->setParameter01(x->syn->idForParameter(pp[id]), clamp01(v), false, false);
    x->noteDeepEdit(pp[id]);
}
#endif
