// TinyStudio plugin - processor test: fake host transport, outputs, MIDI out, dice, loops, state, UI snapshots.
// Build with -DTS_BUILD_TESTS=ON and run: TinyStudioTest [folder-for-screenshots]
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <set>

using namespace juce;

struct FakeHead : AudioPlayHead {
    bool playing = true; double ppq = 0, bpm = 120;
    Optional<PositionInfo> getPosition() const override {
        PositionInfo p; p.setIsPlaying(playing); p.setPpqPosition(ppq); p.setBpm(bpm); p.setTimeSignature(TimeSignature{4, 4}); return p;
    }
};
static double energy(const AudioBuffer<float> &b, int c0, int c1) { double e = 0; for (int c = c0; c <= c1; ++c) for (int i = 0; i < b.getNumSamples(); ++i) e += b.getSample(c, i) * b.getSample(c, i); return e; }
static int fails = 0;
static void check(bool ok, const char *what) { printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++fails; }

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    ScopedJuceInitialiser_GUI gui;
    TinyStudioProcessor p;
    auto layout = p.getBusesLayout();
    p.setBusesLayout(layout);
    FakeHead head; p.setPlayHead(&head);
    p.prepareToPlay(48000, 512);
    const int nch = p.getTotalNumOutputChannels();
    check(nch == 18, "18 output channels (main + 8 stereo track outs)");
    AudioBuffer<float> buf(nch, 512); MidiBuffer midi;
    const double blk = 512.0 / 48000.0 * 120.0 / 60.0;
    auto block = [&] { buf.clear(); midi.clear(); p.processBlock(buf, midi); head.ppq += blk; };
    auto stop = [&] { head.playing = false; block(); };

    // ---- stopped = silent
    head.playing = false; double e = 0; for (int i = 0; i < 40; ++i) { block(); e += energy(buf, 0, 1); }
    check(e < 0.01, "silent while the host is stopped");

    // ---- plays with the host
    head.playing = true; head.ppq = 0; e = 0; for (int i = 0; i < 188; ++i) { block(); e += energy(buf, 0, 17); }
    stop();
    check(e > 10, "plays when the host plays");

    // ---- routing: track 3 (hats) to its own output
    p.setRoute(2, 1); p.midiOut.store(true);
    head.playing = true; head.ppq = 0; double eMain = 0, eOwn3 = 0, eOther = 0; int notes = 0;
    for (int i = 0; i < 188; ++i) {
        block(); eMain += energy(buf, 0, 1); eOwn3 += energy(buf, 6, 7);
        for (int t = 0; t < 8; ++t) if (t != 2) eOther += energy(buf, 2 + t * 2, 3 + t * 2);
        for (auto m : midi) if (m.getMessage().isNoteOn()) ++notes;
    }
    stop();
    check(eOwn3 > 1 && eOther < 1e-6, "track 3 comes out of its own output (pins 7-8), the others stay silent");
    check(eMain > 1, "the rest is still on the main output");
    check(notes > 8, "MIDI out sends the sequencer's notes");

    // ---- dice: capture hat (channel 3) hits over 2 bars, twice
    auto capture = [&](double start, double bars) {
        std::vector<long long> ev; head.ppq = start; head.playing = true; long long f = 0;
        for (int b = 0; b < (int)(bars * 4 / blk); ++b) { block(); for (auto m : midi) if (m.getMessage().isNoteOn() && m.getMessage().getChannel() == 3) ev.push_back(f + m.samplePosition); f += 512; }
        stop(); return ev;
    };
    auto *lock = p.params.getParameter("dicelock");
    lock->setValueNotifyingHost(0.f);
    auto a1 = capture(0, 4), a2 = capture(0, 4);
    check(a1 != a2, "free dice: two passes differ");
    lock->setValueNotifyingHost(1.f);
    auto b1 = capture(0, 4), b2 = capture(0, 4);
    check(b1 == b2 && !b1.empty(), "locked dice: two passes are identical");
    auto c1 = capture(8, 2);
    auto c2 = capture(8, 2);
    check(c1 == c2, "locked dice: starting mid-song repeats too");
    p.params.getParameter("seed")->setValueNotifyingHost(p.params.getParameter("seed")->convertTo0to1(77));
    auto d1 = capture(0, 4);
    check(d1 != b1, "a new seed gives new rolls");
    p.params.getParameter("dicebars")->setValueNotifyingHost(p.params.getParameter("dicebars")->convertTo0to1(1));   // repeat every bar
    auto r1 = capture(0, 4);
    {   // bar 1 hits == bar 2 hits (offset by one bar = 96000 frames)
        std::vector<long long> bar1, bar2; for (auto f : r1) { long long st = (f + 3000) / 6000; if (st < 16) bar1.push_back(st); else if (st < 32) bar2.push_back(st - 16); }
        if (bar1 != bar2) { printf("bar1:"); for (auto f : bar1) printf(" %lld", f); printf("\nbar2:"); for (auto f : bar2) printf(" %lld", f); printf("\n"); }
        check(bar1 == bar2 && !bar1.empty(), "dice repeat '1 bar': every bar rolls the same");
    }
    p.params.getParameter("dicebars")->setValueNotifyingHost(0.f);
    // density
    auto *dens = p.params.getParameter("density");
    dens->setValueNotifyingHost(0.f); auto z = capture(0, 4);
    dens->setValueNotifyingHost(1.f); auto f1 = capture(0, 4);
    dens->setValueNotifyingHost(.5f);
    check(z.empty() && f1.size() == 64, "density: 0 drops every chance step (the starter hats are all chance steps), 1 plays them all");
    printf("      (hats over 4 bars: density 0 -> %d, as written -> %d, density 1 -> %d)\n", (int)z.size(), (int)b1.size(), (int)f1.size());

    // ---- per-track density + random note/velocity (locked dice -> repeatable)
    {
        auto *td = p.params.getParameter("tdens3");
        td->setValueNotifyingHost(0.f); auto h0 = capture(0, 4); td->setValueNotifyingHost(.5f);
        check(h0.empty(), "track density 0 silences track 3's chance steps");
        auto &P = p.engine().patterns[0];
        for (int i = 0; i < 16; i += 2) { auto &st = P.steps[6][i]; st.on = 1; st.nrand = 12; st.vrand = 40; }
        auto notes = [&] {
            std::vector<int> n; head.ppq = 0; head.playing = true;
            for (int b = 0; b < (int)(8 / blk); ++b) { block(); for (auto m : midi) if (m.getMessage().isNoteOn() && m.getMessage().getChannel() == 7) n.push_back(m.getMessage().getNoteNumber() * 1000 + m.getMessage().getVelocity()); }
            stop(); return n;
        };
        auto n1 = notes(), n2 = notes();
        std::set<int> pitches; for (int v : n1) pitches.insert(v / 1000);
        check(n1 == n2 && pitches.size() > 3, "random note/velocity ranges vary the hits, and repeat exactly with the dice locked");
        for (auto &st : P.steps[6]) st = Step();
    }

    // ---- loop: ppq jumps back from 8 to 0 (Reaper's loop) while playing
    {
        head.ppq = 0; head.playing = true; std::vector<long long> kick; long long f = 0;
        for (int b = 0; b < 3 * (int)(8 / blk); ++b) {
            buf.clear(); midi.clear(); p.processBlock(buf, midi);
            for (auto m : midi) if (m.getMessage().isNoteOn() && m.getMessage().getChannel() == 1) kick.push_back(f + m.samplePosition);
            head.ppq += blk; if (head.ppq >= 8.0) head.ppq -= 8.0; f += 512;
        }
        stop();
        bool even = kick.size() >= 23;
        for (size_t i = 1; i < kick.size(); ++i) if (std::abs((kick[i] - kick[i - 1]) - 24000) > 600) even = false;
        printf("      loop x3: %d kicks\n", (int)kick.size());
        check(even, "Reaper loop (2 bars, 3 times): kicks stay on every beat across the jumps");
    }
    // ---- tempo follow: 90 bpm -> kicks every 32000 frames
    {
        head.bpm = 90; head.ppq = 0; head.playing = true; std::vector<long long> kick; long long f = 0;
        const double b90 = 512.0 / 48000.0 * 90.0 / 60.0;
        for (int b = 0; b < 400; ++b) { buf.clear(); midi.clear(); p.processBlock(buf, midi); for (auto m : midi) if (m.getMessage().isNoteOn() && m.getMessage().getChannel() == 1) kick.push_back(f + m.samplePosition); head.ppq += b90; f += 512; }
        stop(); head.bpm = 120;
        bool ok = kick.size() > 4; for (size_t i = 1; i < kick.size(); ++i) if (std::abs((kick[i] - kick[i - 1]) - 32000) > 600) ok = false;
        check(ok, "follows the host tempo (90 BPM)");
    }

    // ---- state: build something, save, wipe, load, compare
    {
        auto &eng = p.engine();
        p.setMachine(5, defs::PLAITS); p.setParam(5, 3, .123f);
        const int galactic = awfx::find("Galactic"), tape = awfx::find("TapeDelay2"), chorus = awfx::find("Chorus");
        p.setInsert(1, 0, galactic);
        Step &s = eng.patterns[2].steps[4][7]; s.on = 1; s.prob = 33; s.cond = 12; s.ratchet = 3; s.micro = -5; s.lock[6] = .77f; s.lprob = 40; s.lflags = 1;
        eng.patterns[2].length[4] = 23; eng.patterns[2].res[4] = 1;
        eng.tracks[3].modSrc[2] = MS_GLFO1 + 1; eng.tracks[3].modDst[2] = 5;
        eng.lfos[1].dest[0] = 3 * defs::DEST_STRIDE + 6; eng.lfos[1].depth[0] = .4f;
        eng.songPat[0] = 2; eng.songRep[0] = 3; eng.songPat[1] = 0; eng.songRep[1] = 1; eng.songLen.store(2);
        p.setMasterFx(1, tape);
        p.setSendFx(1, chorus);
        p.setRoute(6, 1);
        p.selectPattern(3);
        MemoryBlock st; p.getStateInformation(st);
        p.initProject();
        check(eng.patterns[2].steps[4][7].on == 0, "init clears the project");
        p.setStateInformation(st.getData(), (int)st.getSize());
        const Step &r = eng.patterns[2].steps[4][7];
        check(r.on && r.prob == 33 && r.cond == 12 && r.ratchet == 3 && r.micro == -5 && std::abs(r.lock[6] - .77f) < 1e-4 && r.lprob == 40 && r.lflags == 1, "state: step, chance, condition, ratchet, micro, p-lock restored");
        check(eng.patterns[2].length[4] == 23 && eng.patterns[2].res[4] == 1, "state: length + resolution restored");
        check(p.extras[5].machine == defs::PLAITS && std::abs(p.getParam(5, 3) - .123f) < 1e-4, "state: engine + knob restored");
        check(p.extras[1].insType[0] == galactic && p.mfxType[1] == tape && p.sendType[1] == chorus, "state: inserts, master FX + send FX restored (Airwindows, by name)");
        check(eng.tracks[3].modSrc[2] == MS_GLFO1 + 1 && eng.tracks[3].modDst[2] == 5, "state: mod matrix restored");
        check(eng.lfos[1].dest[0] == 3 * defs::DEST_STRIDE + 6 && std::abs(eng.lfos[1].depth[0] - .4f) < 1e-4, "state: LFO restored");
        check(eng.songLen.load() == 2 && eng.songPat[0] == 2 && eng.songRep[0] == 3 && !eng.songMode.load(), "state: song rows kept, song mode off");
        check(eng.route[6].load() == 1 && eng.route[2].load() == 1, "state: outputs restored");
        check(eng.queuedPattern.load() == 3, "state: selected pattern restored");
        MemoryBlock st2; p.getStateInformation(st2);
        check(st == st2, "state: save -> load -> save is identical");
        eng.songMode.store(false);
    }

    // ---- import an app-style project (no plugin section, old LFO stride, Surge track)
    {
        auto o = new DynamicObject();
        o->setProperty("format", "tinystudio-1"); o->setProperty("name", "from tablet"); o->setProperty("bpm", 97.0);
        Array<var> tracks; auto t0 = new DynamicObject(); t0->setProperty("machine", 26); tracks.add(var(t0)); o->setProperty("tracks", tracks);
        Array<var> lfos; auto l0 = new DynamicObject(); Array<var> d; d.add(1 * 16 + 3); d.add(-1); d.add(-1); l0->setProperty("dest", d); lfos.add(var(l0)); o->setProperty("lfos", lfos);
        File f = File::getSpecialLocation(File::tempDirectory).getChildFile("ts_app_project.json");
        f.replaceWithText(JSON::toString(var(o)));
        String err; bool ok = p.importProjectFile(f, err);
        check(ok && p.extras[0].machine == M_SYNTH && p.engine().lfos[0].dest[0] == 1 * defs::DEST_STRIDE + 3, "imports an app project (Surge XT track -> Poly Synth, old LFO targets converted)");
    }

    // ---- save as default -> new instances start from it
    {
        TinyStudioProcessor::clearDefault();
        p.initProject();
        p.setMachine(5, 20); p.setParam(5, 3, .321f); p.engine().patterns[0].steps[5][3].on = 1;
        p.params.getParameter("density")->setValueNotifyingHost(.8f);
        check(p.saveAsDefault(), "save as default writes the file");
        TinyStudioProcessor q;
        check(q.extras[5].machine == 20 && std::abs(q.getParam(5, 3) - .321f) < 1e-4 && q.engine().patterns[0].steps[5][3].on && std::abs(q.params.getParameter("density")->getValue() - .8f) < 1e-3,
              "a new instance opens with the saved default (sounds, steps, density)");
        q.setMachine(5, 0); q.newProject();
        check(q.extras[5].machine == 20, "New project goes back to the saved default");
        TinyStudioProcessor::clearDefault();
        TinyStudioProcessor r;
        check(r.extras[5].machine == 5 && !r.engine().patterns[0].steps[5][3].on && std::abs(r.params.getParameter("density")->getValue() - .5f) < 1e-3, "after forgetting it, new instances use the starter beat");
        p.params.getParameter("density")->setValueNotifyingHost(.5f);
    }

    // ---- engine defaults when switching engines (sampler: start at 0, no transpose)
    {
        p.setMachine(4, 20);
        check(p.getParam(4, 0) == .5f && p.getParam(4, 1) == 0.f && p.getParam(4, 2) == 1.f && p.getParam(4, 7) == 0.f, "Sampler starts with its defaults (pitch 0, start 0, full length, no drive)");
        bool all = true;
        for (int m = 0; m < defs::machineCount(); ++m) {
            if (m == defs::SURGEXT) continue;
            p.setMachine(3, m);
            for (int i = 0; i < 12; ++i) if (std::abs(p.getParam(3, i) - defs::paramDefault(m, i)) > 1e-6f && !(defs::isPatchEngine(m))) all = false;
        }
        check(all, "every engine gets its own default knob values");
    }
    // ---- browsing samples in a folder
    {
        File dir = File::getSpecialLocation(File::tempDirectory).getChildFile("ts_browse"); dir.deleteRecursively(); dir.createDirectory();
        for (auto n : {"kick 2.wav", "kick 10.wav", "snare.wav", "notes.txt"}) {
            File f = dir.getChildFile(n);
            if (f.hasFileExtension("txt")) { f.replaceWithText("x"); continue; }
            WavAudioFormat wf; std::unique_ptr<AudioFormatWriter> w(wf.createWriterFor(new FileOutputStream(f), 44100, 1, 16, {}, 0));
            AudioBuffer<float> b(1, 4410); for (int i = 0; i < 4410; ++i) b.setSample(0, i, std::sin(i * .1f) * .5f); w->writeFromAudioSampleBuffer(b, 0, 4410);
        }
        p.setMachine(4, 20);
        p.loadSample(4, dir.getChildFile("kick 2.wav"));
        auto names = [&] { return File(p.extras[4].samplePath).getFileName(); };
        check(p.sampleSiblings(4).size() == 3, "finds the 3 audio files in the folder (ignores other files)");
        p.browseSample(4, 1); const String n1 = names();
        p.browseSample(4, 1); const String n2 = names();
        p.browseSample(4, 1); const String n3 = names();
        p.browseSample(4, -1); const String n4 = names();
        printf("      next: %s, %s, %s; prev: %s\n", n1.toRawUTF8(), n2.toRawUTF8(), n3.toRawUTF8(), n4.toRawUTF8());
        check(n1 == "kick 10.wav" && n2 == "snare.wav" && n3 == "kick 2.wav" && n4 == "snare.wav", "next / previous step through the folder in name order and wrap around");
    }

    // ---- UI snapshots of every page
    if (argc > 1) {
        p.initProject();
        auto &eng = p.engine();
        for (int i = 0; i < 16; ++i) { auto &s = eng.patterns[0].steps[6][i]; if (i % 3 == 0) { s.on = 1; s.prob = (uint8_t)(30 + i * 4); s.note = (uint8_t)(48 + i); } }
        eng.patterns[0].steps[2][5].lock[1] = .2f; eng.patterns[0].steps[2][6].cond = 12; eng.patterns[0].steps[2][10].ratchet = 3;
        p.setInsert(2, 0, awfx::find("Galactic"));
        head.ppq = 2.25; head.playing = true; for (int i = 0; i < 20; ++i) block();
        std::unique_ptr<TinyStudioEditor> ed(dynamic_cast<TinyStudioEditor *>(p.createEditor()));
        ed->setSize(1280, 820);
        ed->ui.selectTrack(2);
        for (int pg = 0; pg < 6; ++pg) {
            if (pg == 0) ed->ui.step = 5;
            if (pg == 1) ed->ui.step = -1;
            ed->showPage(pg); ed->refreshAll(); ed->resized();
            for (int i = 0; i < 3; ++i) { MessageManager::getInstance()->runDispatchLoopUntil(30); }
            auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.f);
            File out = File(argv[1]).getChildFile("page" + String(pg) + ".png"); out.deleteFile();
            FileOutputStream os(out); PNGImageFormat().writeImageToStream(img, os);
        }
        // sample page with a sample, and the New project dialog
        p.setMachine(2, 9);
        p.loadSample(2, File::getSpecialLocation(File::tempDirectory).getChildFile("ts_browse").getChildFile("snare.wav"));
        ed->ui.selectTrack(2); ed->showPage(1); ed->refreshAll();
        for (int i = 0; i < 3; ++i) MessageManager::getInstance()->runDispatchLoopUntil(30);
        { auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.f); File out = File(argv[1]).getChildFile("sample.png"); out.deleteFile(); FileOutputStream os(out); PNGImageFormat().writeImageToStream(img, os); }
        bool cleared = false;
        ed->confirm("New project", "Clear every pattern, sound, sample and setting and start again from the starter beat?", "Clear everything", [&] { cleared = true; });
        for (int i = 0; i < 3; ++i) MessageManager::getInstance()->runDispatchLoopUntil(30);
        { auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.f); File out = File(argv[1]).getChildFile("dialog.png"); out.deleteFile(); FileOutputStream os(out); PNGImageFormat().writeImageToStream(img, os); }
        ed->keyPressed(KeyPress(KeyPress::returnKey));
        for (auto *c : ed->getChildren()) if (c->getWidth() == ed->getWidth() && c->getHeight() == ed->getHeight() && c->isVisible()) c->keyPressed(KeyPress(KeyPress::returnKey));
        MessageManager::getInstance()->runDispatchLoopUntil(30);
        check(cleared, "in-window confirm dialog runs its action");
        printf("wrote page snapshots to %s\n", argv[1]);
        stop();
    }
    p.releaseResources();
    printf(fails ? "\n%d FAILED\n" : "\nALL PASSED\n", fails);
    return fails ? 1 : 0;
}
