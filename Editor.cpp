#include "Plugin.h"
#include "Studio.h"
using namespace juce;
using namespace studio;
using namespace pan;
namespace {
constexpr int W = 1240, H = 686;
enum Action { Prev = 100, Next, Bank, Save, Import, Rename, Settings, Info, Panic, Tap, Close };
struct Hit {
    R r;
    int id;
    bool knob = false;
    int option = -1;
};
using Files = Array<File>;
class Panel final : public AudioProcessorEditor, private Timer {
    Panaphill &proc;
    Image room;
    std::vector<Hit> hits;
    Patch values{}, baseline{};
    float meters[2]{}, peakDb = -80;
    int dragId = -1, hover = -1, overlay = 0, baseIndex = 0;
    float startVal = 0;
    bool playingKey = false;
    String status, baseName;
    double statusUntil = 0, lastTap = 0;
    File current;
    std::unique_ptr<FileChooser> chooser;
    static double now() { return juce::Time::getMillisecondCounterHiRes(); }
    static File folder() {
        return File::getSpecialLocation(File::userApplicationDataDirectory)
            .getChildFile("Panaphill")
            .getChildFile("Presets");
    }
    void flash(String s) {
        status = s;
        statusUntil = now() + 3400;
        repaint();
    }
    void timerCallback() override {
        for (int i = 0; i < 2; ++i)
            meters[i] = std::max(meters[i] * .86f, proc.peaks[i].exchange(0));
        peakDb = Decibels::gainToDecibels(std::max(meters[0], meters[1]), -80.f);
        repaint();
    }
    float zoom() const { return float(getWidth()) / W; }
    Pt pt(const MouseEvent &e) const { return e.position / zoom(); }
    Hit at(Pt p) const {
        for (auto it = hits.rbegin(); it != hits.rend(); ++it)
            if (it->r.contains(p))
                return *it;
        return {{}, -1};
    }
    void hit(R r, int id, bool knob = false, int op = -1) { hits.push_back({r, id, knob, op}); }
    void button(Graphics &g, R r, String s, int id, bool chosen = false, int option = -1) {
        rect(g, r, chosen ? coral : rgb(hover == id ? 0x47474c : 0x303034), 5);
        g.setColour(Colours::white.withAlpha(.11f));
        g.drawRoundedRectangle(r.reduced(.5f), 5, 1);
        label(g, s, r, 15, chosen ? ink : paper);
        hit(r, id, false, option);
    }
    String readout(int id) const {
        if (id == Manual)
            return playing[int(values[id])];
        if (id == Output)
            return routing[int(values[id])];
        if (id == Mode)
            return modes[int(values[id])];
        if (spec[id].step == 1)
            return values[id] > .5f ? "On" : "Off";
        if (id == Master && values[id] <= -59.99f)
            return "Mute";
        return String(values[id], spec[id].step < .1f ? 2 : 1) + " " + spec[id].unit;
    }
    void knob(Graphics &g, float x, float y, float r, int id, String caption, C text, C accent,
              bool silver = false) {
        float v = proc.param(id).getValue();
        float a = -2.43f + 4.86f * v;
        R area(x - r - 6, y - r - 7, 2 * r + 12, 2 * r + 32);
        hit(area, id, true);
        for (int i = 0; i < 2; i++) {
            Path arc;
            arc.addCentredArc(x, y, r + 4, r + 4, 0, -2.43f, i ? a : 2.43f, true);
            g.setColour(i ? accent : text.withAlpha(.29f));
            g.strokePath(arc, PathStrokeType(2.6f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        dot(g, x + 1, y + 3, r + 1.5f, Colours::black.withAlpha(.41f));
        dot(g, x, y, r, rgb(0x151414));
        g.setGradientFill(ColourGradient(silver ? rgb(0xfff9e8) : rgb(0x615e59), x, y - r,
                                         silver ? rgb(0xa6a39f) : rgb(0x1e1e21), x, y + r, false));
        g.fillEllipse(x - r + 1, y - r + 1, 2 * r - 2, 2 * r - 2);
        dot(g, x, y, r - 3, silver ? rgb(0xe4ddca) : rgb(0x27272b));
        line(g, x + std::sin(a) * r * .36f, y - std::cos(a) * r * .36f, x + std::sin(a) * r * .89f,
             y - std::cos(a) * r * .89f, silver ? ink : cream, 2.4f);
        if (hover == id || dragId == id) {
            g.setColour(accent);
            g.drawEllipse(x - r, y - r, 2 * r, 2 * r, 1.3f);
        }
        label(g, dragId == id ? readout(id) : caption, {x - r - 16, y + r + 5, 2 * r + 32, 19}, 13.8f, text);
    }
    void led(Graphics &g, float x, float y, bool on, C c) {
        dot(g, x, y, 5, rgb(0x211c1c));
        dot(g, x, y, 3.8f, on ? c : c.darker(2.5f));
        if (on) {
            glow(g, x, y, 14, c.withAlpha(.42f));
            dot(g, x - 1, y - 1, 1.5f, cream);
        }
    }
    void foot(Graphics &g, float x, float y, int id, String name, C color) {
        dot(g, x + 1, y + 3, 18, Colours::black.withAlpha(.5f));
        for (auto pair : {std::pair<float, int>{17.f, 0xc0ad99},
                          {15.f, 0x423e3d},
                          {12.f, 0xffefd9},
                          {10.f, 0x918a82},
                          {8.f, 0xccc6b9}})
            dot(g, x, y, pair.first, rgb(pair.second));
        label(g, name, {x - 42, y + 20, 84, 20}, 13, color);
        hit({x - 36, y - 25, 72, 65}, id);
    }
    void tabs(Graphics &g) {
        label(g, "PANAPHILL", {88, 174, 142, 36}, 23, ink, Justification::centredLeft,
              Font::bold | Font::italic);
        label(g, "ELECTRONIC  ORGAN", {89, 205, 149, 16}, 11.8f, ink, Justification::centredLeft);
        for (int i = 0; i < 10; ++i) {
            int id = i < 8 ? i : (i == 8 ? Vibrato : Reverbeo);
            float x = 237.f + i * 39 + (i >= 3 ? 13 : 0) + (i >= 8 ? 13 : 0);
            bool on = values[id] > .5f;
            R r(x, 196, 36, 43);
            label(g,
                  i < 3    ? String(i == 0   ? "8'"
                                    : i == 1 ? "4'"
                                             : "2'")
                  : i < 8  ? String(i - 2)
                  : i == 8 ? String("VIB")
                           : String("REV"),
                  {x, 174, 36, 21}, 14, ink);
            rect(g, r.translated(0, 2), rgb(0x74675b), 3);
            rect(g, r, rgb(0x191816), 3);
            auto face = r.reduced(2).withTrimmedBottom(on ? 1.f : 6.f).translated(0, on ? 1.f : 0.f);
            grad(g, face, on ? rgb(0x9c3818) : rgb(0x454440), on ? rgb(0xe76932) : rgb(0x202122), 3);
            rect(g, {x + 10, on ? 227.f : 201.f, 16, 2.6f}, on ? cream : dim.withAlpha(.6f), 1);
            hit(r.expanded(0, 7), id);
        }
        label(g, "OCTAVE", {231, 240, 128, 20}, 12, ink);
        label(g, "VOX", {365, 240, 195, 20}, 12, ink);
        label(g, "EFFECTS", {572, 240, 86, 20}, 12, ink);
        for (int i = 0; i < 6; i++)
            line(g, 92, 233.f + i * 5, 210, 233.f + i * 5, rgb(0x574535), 2);
        line(g, 89, 265, 662, 265, rgb(0x948474));
        for (int i = 0; i < 3; i++) {
            R r(90.f + 53 * i, 285, 51, 30);
            bool on = int(values[Manual]) == i;
            rect(g, r, on ? rgb(0x9a3e20) : rgb(0x35312d), 3);
            label(g, playing[i], r, 13, cream);
            hit(r, Manual, false, i);
        }
        label(g, "MANUAL", {92, 316, 153, 18}, 11.5f, ink);
        int ids[] = {Balance, Rate, Depth, Spring, pan::Expression};
        const char *names[] = {"Balance", "Rate", "Vibrato", "Reverbeo", "Swell"};
        for (int i = 0; i < 5; i++)
            knob(g, 292.f + 83 * i, 294, 19, ids[i], names[i], ink, rgb(0xb64520));
    }
    // Perspective is shared by drawing and hit testing, including raised keys.
    static float keyX(float i, float t) { return 69 - 14 * t + (610 + 28 * t) * i / 29.f; }
    static bool black(int n) { return (0x54a & (1 << (n % 12))) != 0; }
    static Path keyShape(int i, int w) {
        if (!black(i))
            return poly({{keyX(float(w), 0), 356},
                         {keyX(w + 1.f, 0) - 1, 356},
                         {keyX(w + 1.f, 1) - 1, 474},
                         {keyX(float(w), 1), 474}});
        return poly({{keyX(w - .29f, 0), 356},
                     {keyX(w + .29f, 0), 356},
                     {keyX(w + .31f, .62f), 429},
                     {keyX(w - .31f, .62f), 429}});
    }
    static int keyAt(Pt pos) {
        for (int pass = 1; pass >= 0; --pass) {
            int w = 0;
            for (int i = 0; i < 49; ++i) {
                if (black(i) == bool(pass) && keyShape(i, w).contains(pos))
                    return 36 + i;
                if (!black(i))
                    ++w;
            }
        }
        return -1;
    }
    void keyboard(Graphics &g) {
        auto bits = proc.notes.load();
        fill(g, poly({{68, 356}, {680, 356}, {695, 490}, {54, 490}}), rgb(0x302722));
        for (int pass = 0; pass < 2; ++pass) {
            int w = 0;
            for (int i = 0; i < 49; i++) {
                bool blk = black(i), active = (bits & (uint64_t(1) << i)) != 0;
                if (blk == bool(pass)) {
                    auto path = keyShape(i, w);
                    if (!blk) {
                        grad(g, {keyX(float(w), 1), 471, 21, 18}, rgb(0xbcab95), rgb(0x897a68), 1);
                        if (active)
                            path.applyTransform(AffineTransform::translation(0, 5));
                        g.setGradientFill(ColourGradient(active ? coral : rgb(0xb4a995), 0, 356,
                                                         active ? rgb(0xffb16f) : rgb(0xfff9eb), 0, 437,
                                                         false));
                        g.fillPath(path);
                        if (i < 17 && values[Manual] == 2)
                            label(g, chordNames[i], {keyX(float(w), 1), 444, 21, 22}, 12, ink);
                    } else {
                        g.setColour(Colours::black.withAlpha(.31f));
                        g.fillPath(path, AffineTransform::translation(3, 5));
                        fill(g, path, active ? rgb(0xc75823) : rgb(0x101013));
                        line(g, keyX(w - .19f, 0), 358, keyX(w - .21f, .54f), 418, rgb(0x4e4c4a), 1.25f);
                        rect(g, {keyX(w - .23f, .58f), 417, 10, 3}, rgb(0x484441), 1);
                        if (i < 17 && values[Manual] == 2)
                            label(g, chordNames[i], {keyX(w - .5f, .5f), 394, 21, 18}, 10, cream);
                    }
                }
                if (!blk)
                    w++;
            }
        }
        if (values[Manual] > 0)
            rect(g, {keyX(10, 0) - 3, 340, 6, 14}, coral, 1);
    }
    void pedals(Graphics &g) {
        C dark = rgb(0x301b17), lilac = rgb(0xd1c7ff);
        label(g, "ANDAZ", {745, 218, 162, 39}, 35, dark, Justification::centred, Font::italic | Font::bold);
        label(g, "F  U  Z  Z", {749, 253, 155, 22}, 17, dark);
        knob(g, 788, 310, 21, Drive, "Fuzz", dark, cream);
        knob(g, 864, 310, 21, Level, "Level", dark, cream);
        knob(g, 826, 380, 19, Tone, "Tone", dark, cream);
        led(g, 780, 444, values[FuzzOn] > .5f, rgb(0xffeb62));
        foot(g, 826, 444, FuzzOn, values[FuzzOn] > .5f ? "ON" : "BYPASS", dark);
        label(g, "Vitalis", {943, 165, 258, 47}, 42, paper, Justification::centred, Font::italic | Font::bold,
              "Georgia");
        label(g, "S T E R E O   R E V E R B", {943, 208, 258, 19}, 12.5f, lilac);
        int ids[] = {Blend, pan::Time, Damping, Feedback, Predelay};
        const char *names[] = {"Blend", "Time", "Tone", "Feedback", "Pre-delay"};
        for (int i = 0; i < 5; i++)
            knob(g, 987.f + 85 * (i % 3), 264.f + 78 * (i / 3), 20, ids[i], names[i], paper, lilac, true);
        knob(g, 1157, 342, 20, Mode, "Mode", paper, lilac, true);
        R display(962, 391, 221, 28);
        rect(g, display, rgb(0x17142d), 4);
        label(g, String("0") + String(1 + int(values[Mode])) + "    " + readout(Mode).toUpperCase() + "    v",
              display, 14.7f, lilac);
        hit(display, Mode);
        led(g, 970, 447, values[SpaceOn] > .5f, mint);
        foot(g, 1010, 447, SpaceOn, values[SpaceOn] > .5f ? "ON" : "BYPASS", paper);
        led(g, 1180, 447, values[Freeze] > .5f, coral);
        foot(g, 1137, 447, Tap, "TAP", paper);
        R hold(1054, 433, 44, 28);
        rect(g, hold, values[Freeze] > .5f ? coral : rgb(0x464064), 4);
        label(g, "HOLD", hold, 12, values[Freeze] > .5f ? ink : paper);
        hit(hold, Freeze);
    }
    void bars(Graphics &g) {
        rect(g, {0, 0, W, 78}, rgb(0x19191b));
        for (int i = 0; i < 5; i++) {
            float h = 18 + 14 * std::sin(.78f * i);
            rect(g, {29.f + 6 * i, 39 - h / 2, 4, h}, coral, 2);
        }
        label(g, "Panaphill", {70, 11, 190, 53}, 34, cream, Justification::centredLeft,
              Font::bold | Font::italic);
        bool dirty = false;
        for (int i = 0; i < Count; i++)
            if (std::abs(values[i] - baseline[i]) > .001f)
                dirty = true;
        button(g, {276, 19, 38, 40}, "<", Prev);
        R bank(319, 19, 279, 40);
        button(g, bank, "", Bank);
        label(g, proc.name() + (dirty ? "  *" : ""), bank.reduced(15, 0).withTrimmedRight(18), 17, paper,
              Justification::centredLeft);
        label(g, "v", {567, 19, 25, 40}, 14, dim);
        button(g, {603, 19, 38, 40}, ">", Next);
        button(g, {660, 19, 66, 40}, "Save", Save, true);
        button(g, {732, 19, 78, 40}, "Import", Import);
        button(g, {816, 19, 85, 40}, "Rename", Rename);
        button(g, {1039, 19, 94, 40}, "Settings", Settings);
        button(g, {1140, 19, 69, 40}, "Info", Info);
        rect(g, {0, 589, W, 97}, rgb(0x1b1b1e));
        line(g, 0, 589, W, 589, rgb(0x5d5044));
        led(g, 33, 638, proc.notes.load() != 0, mint);
        label(g, "MIDI", {48, 624, 45, 27}, 14, paper, Justification::centredLeft);
        button(g, {104, 619, 65, 37}, "Panic", Panic);
        label(g, "OUTPUT", {209, 604, 154, 22}, 12, dim, Justification::centredLeft);
        button(g, {209, 628, 161, 36}, readout(Output) + "    v", Output);
        int h = dragId >= 0 ? dragId : hover;
        String hint = now() < statusUntil   ? status
                      : h >= 0 && h < Count ? String(spec[h].name) + "    /    " + readout(h)
                      : values[Output] == 2
                          ? String("Dry / spring stems    /    Pedals bypassed")
                          : String("C2  -  C6     /     49 keys     /     ") + readout(Manual);
        if (playingKey && proc.mouseKey.load() >= 36) {
            int note = proc.mouseKey.load();
            hint = String("Key    /    ") + MidiMessage::getMidiNoteName(note, true, true, 4);
            if (note < 53 && values[Manual] == 2)
                hint += "    /    " + String(chordNames[note - 36]);
        }
        label(g, hint, {175, 536, 890, 32}, 17, cream, Justification::centred, Font::plain);
        line(g, 414, 609, 414, 666, rgb(0x424044));
        line(g, 1021, 609, 1021, 666, rgb(0x424044));
        for (int i = 0; i < 2; ++i) {
            float y = 621.f + 23 * i;
            label(g, i ? "R" : "L", {448, y - 5, 24, 20}, 14, dim);
            float dbVal = Decibels::gainToDecibels(meters[i], -60.f);
            for (int j = 0; j < 60; j++) {
                C c = j < 48 ? mint : j < 56 ? rgb(0xffc264) : rgb(0xfe754e);
                rect(g, {480.f + 7 * j, y, 5, 11}, dbVal > j - 60 ? c : c.withAlpha(.12f), 1);
            }
        }
        for (int i = 0; i < 6; i++)
            label(g, i == 5 ? "0" : String(-60 + 12 * i), {466.f + 84 * i, 599, 28, 17}, 11, dim);
        label(g, peakDb < -79 ? "-inf" : String(peakDb, 1), {911, 613, 91, 31}, 22, paper);
        label(g, "dBFS", {910, 644, 90, 17}, 12, dim);
        knob(g, 1088, 632, 24, Master, "Master", paper, coral);
        label(g, readout(Master), {1123, 616, 96, 32}, 18, cream);
    }
    void modal(Graphics &g) {
        hits.clear();
        rect(g, {0, 0, W, H}, Colours::black.withAlpha(.62f));
        R box(310, 147, 620, 393);
        shade(g, box, 13);
        rect(g, box, rgb(0x242428), 13);
        button(g, {860, 167, 47, 35}, "x", Close);
        label(g, overlay == Info ? "Panaphill   /   " JucePlugin_VersionString : "Instrument settings", {343, 163, 509, 44}, 26,
              cream, Justification::centredLeft);
        if (overlay == Info) {
            StringArray lines{"The early Philicorda   /   12 oscillators, 73 pitches",
                              "Play MIDI 36-84 or drag across the keys. CC11 controls swell.",
                              "CC1 adds vibrato. CC64 sustains. Pitch bend spans two semitones.",
                              "Split and Chords use the lowest 17 keys. Vox 3 has its own 2' feed.",
                              "Drag knobs vertically. Shift is fine adjustment. Double-click resets.",
                              "Tap twice for pre-delay. Hold latches the Vitalis tail.",
                              "Dry L / Spring R prints separate stems and bypasses both pedals.",
                              "Save creates a .panaphill file. Open your bank from the preset name."};
            int y = 222;
            for (auto &s : lines) {
                label(g, s, {345, float(y), 555, 30}, 16.6f, paper, Justification::centredLeft, Font::plain);
                y += 35;
            }
        } else {
            knob(g, 433, 288, 34, Tune, "Tune", cream, coral);
            knob(g, 621, 288, 34, Age, "Spread", cream, coral);
            knob(g, 809, 288, 34, Contact, "Contact", cream, coral);
            for (int i = 0; i < 3; i++)
                label(g,
                      readout(i == 0   ? Tune
                              : i == 1 ? Age
                                       : Contact),
                      {364.f + 188 * i, 349, 138, 26}, 17, dim);
            label(g, "OUTPUT ROUTING", {348, 399, 461, 26}, 14, dim, Justification::centredLeft);
            for (int i = 0; i < 3; i++)
                button(g, {348.f + 182 * i, 436, 173, 42}, routing[i], Output, int(values[Output]) == i, i);
            label(g, "Separate stems bypass both pedals.", {348, 485, 536, 30}, 16, dim,
                  Justification::centredLeft, Font::plain);
        }
    }
    void useFactory(int index) {
        baseIndex = (index + bankSize) % bankSize;
        current = File();
        baseline = factory(baseIndex);
        baseName = presets[baseIndex];
        proc.load(baseline, baseName, true);
    }
    bool writeFile(File path) {
        if (!path.getParentDirectory().createDirectory())
            return false;
        String name = path.getFileNameWithoutExtension();
        if (!path.replaceWithText(proc.encode(name)->toString()))
            return false;
        proc.rename(name);
        current = path;
        baseline = proc.snapshot();
        baseName = name;
        flash("Saved    /    " + name);
        return true;
    }
    void readFile(File file, bool imported) {
        if (!file.existsAsFile() || file.getSize() > 65536) {
            flash("Missing or oversized preset");
            return;
        }
        auto xml = XmlDocument::parse(file);
        Patch p{};
        if (!Panaphill::decode(xml.get(), p)) {
            flash("Invalid Panaphill preset");
            return;
        }
        baseName = file.getFileNameWithoutExtension();
        baseline = p;
        proc.load(p, baseName, true);
        current = file;
        if (imported && file.getParentDirectory() != folder()) {
            auto dest = folder().getNonexistentChildFile(baseName, ".panaphill");
            current = File();
            if (!writeFile(dest)) {
                flash("Loaded, but could not save to the user bank");
                return;
            }
        }
        flash("Loaded    /    " + proc.name());
    }
    void fileDialog(bool save) {
        folder().createDirectory();
        auto path =
            save ? folder().getChildFile(File::createLegalFileName(proc.name()) + ".panaphill") : folder();
        chooser = std::make_unique<FileChooser>(save ? "Save preset as" : "Import preset", path,
                                                "*.panaphill", true, false, this);
        int flags = FileBrowserComponent::canSelectFiles |
                    (save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                          : FileBrowserComponent::openMode);
        chooser->launchAsync(flags,
                             [safe = Component::SafePointer<Panel>(this), save](const FileChooser &fc) {
                                 if (!safe)
                                     return;
                                 auto f = fc.getResult();
                                 if (f == File())
                                     return;
                                 if (save) {
                                     auto dest = f.withFileExtension(".panaphill");
                                     if (dest != f && dest.exists()) {
                                         safe->flash("Preset already exists. Select its full filename.");
                                         return;
                                     }
                                     if (!safe->writeFile(dest))
                                         safe->flash("Could not save this preset");
                                 } else
                                     safe->readFile(f, true);
                             });
    }
    void renamePreset() {
        auto *win = new AlertWindow("Rename preset", "Factory sounds are saved as user copies.",
                                    MessageBoxIconType::NoIcon, this);
        win->addTextEditor("title", proc.name(), "Name");
        win->addButton("Save", 1, KeyPress(KeyPress::returnKey));
        win->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        win->enterModalState(
            true,
            ModalCallbackFunction::create([safe = Component::SafePointer<Panel>(this), win](int result) {
                if (!safe || !result)
                    return;
                String name =
                    File::createLegalFileName(win->getTextEditorContents("title").trim()).substring(0, 64);
                if (name.isEmpty() || name == "." || name == "..") {
                    safe->flash("Choose a valid name");
                    return;
                }
                auto old = safe->current;
                auto file = folder().getChildFile(name + ".panaphill");
                if (file.exists() && file != old) {
                    safe->flash("Name already in use");
                    return;
                }
                if (!safe->writeFile(file)) {
                    safe->flash("Could not save the renamed preset");
                    return;
                }
                if (old != file && old.getParentDirectory() == folder() && old.existsAsFile() &&
                    !old.moveToTrash())
                    safe->flash("Saved new preset. Original file kept.");
            }),
            true);
    }
    void menu(int id) {
        PopupMenu m;
        Files files;
        if (id == Bank) {
            m.addSectionHeader("Factory");
            for (int i = 0; i < bankSize; i++)
                m.addItem(i + 1, presets[i], true, proc.name() == presets[i]);
            files = folder().findChildFiles(File::findFiles, false, "*.panaphill");
            files.sort();
            if (files.size())
                m.addSectionHeader("User");
            for (int i = 0; i < files.size(); i++)
                m.addItem(100 + i, files[i].getFileNameWithoutExtension(), true, current == files[i]);
        } else
            for (int i = 0; i <= int(spec[id].hi); i++)
                m.addItem(1 + i, id == Output ? routing[i] : modes[i], true, int(values[id]) == i);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(
                            Rectangle<int>(1, 1).withPosition(Desktop::getMousePosition())),
                        [safe = Component::SafePointer<Panel>(this), id, files](int result) {
                            if (!safe || !result)
                                return;
                            if (id != Bank)
                                safe->proc.change(id, float(result - 1));
                            else if (result >= 100)
                                safe->readFile(files[result - 100], false);
                            else
                                safe->useFactory(result - 1);
                        });
    }
    void action(Hit h) {
        int id = h.id;
        switch (id) {
        case Prev:
            useFactory(baseIndex - 1);
            break;
        case Next:
            useFactory(baseIndex + 1);
            break;
        case Bank:
        case Mode:
            menu(id);
            break;
        case Output:
            if (h.option >= 0)
                proc.change(id, float(h.option));
            else
                menu(id);
            break;
        case Save:
        case Import:
            fileDialog(id == Save);
            break;
        case Rename:
            renamePreset();
            break;
        case Info:
        case Settings:
            overlay = id;
            break;
        case Close:
            overlay = 0;
            break;
        case Panic:
            proc.mouseKey = -1;
            proc.panic = true;
            proc.change(Freeze, 0);
            flash("All notes and tails cleared");
            break;
        case Tap: {
            double diff = now() - lastTap;
            lastTap = now();
            if (diff >= 30 && diff <= 2000) {
                proc.change(Predelay, float(diff));
                flash("Pre-delay    /    " + String(diff, 0) + " ms");
            } else
                flash("Tap again within two seconds");
            break;
        }
        default:
            if (id >= 0 && id < Count)
                proc.change(id, h.option >= 0 ? float(h.option) : float(values[id] < .5f));
        }
    }

  public:
    explicit Panel(Panaphill &p) : AudioProcessorEditor(&p), proc(p) {
        baseline = p.snapshot();
        baseName = p.name();
        for (int i = 0; i < bankSize; i++)
            if (baseName == presets[i]) {
                baseIndex = i;
                baseline = factory(i);
            }
        auto possible = folder().getChildFile(File::createLegalFileName(baseName) + ".panaphill");
        if (possible.existsAsFile())
            current = possible;
        room = Image(Image::RGB, W, H, true);
        Graphics bg(room);
        studioRoom(bg);
        setOpaque(true);
        setResizable(true, true);
        setResizeLimits(868, 480, 1984, 1098);
        getConstrainer()->setFixedAspectRatio(double(W) / H);
        setSize(W, H);
        startTimerHz(30);
    }
    ~Panel() override {
        endDrag();
        proc.mouseKey = -1;
    }
    void paint(Graphics &g) override {
        g.fillAll(rgb(0x19191b));
        g.addTransform(AffineTransform::scale(zoom()));
        g.drawImageAt(room, 0, 0);
        values = proc.snapshot();
        hits.clear();
        tabs(g);
        keyboard(g);
        pedals(g);
        bars(g);
        if (overlay)
            modal(g);
    }
    void mouseMove(const MouseEvent &e) override {
        auto pos = pt(e);
        auto h = at(pos);
        hover = h.id;
        setMouseCursor(h.knob                                        ? MouseCursor::UpDownResizeCursor
                       : h.id >= 0 || (!overlay && keyAt(pos) != -1) ? MouseCursor::PointingHandCursor
                                                                     : MouseCursor::NormalCursor);
    }
    void mouseExit(const MouseEvent &) override { hover = -1; }
    void mouseDown(const MouseEvent &e) override {
        auto pos = pt(e);
        auto h = at(pos);
        if (h.knob) {
            if (e.getNumberOfClicks() > 1) {
                proc.change(h.id, spec[h.id].init);
                return;
            }
            dragId = h.id;
            startVal = proc.param(dragId).getValue();
            proc.param(dragId).beginChangeGesture();
        } else if (h.id >= 0)
            action(h);
        else if (!overlay && keyAt(pos) >= 0) {
            playingKey = true;
            proc.mouseKey = keyAt(pos);
        } else if (overlay && !R(310, 147, 620, 393).contains(pos))
            overlay = 0;
        repaint();
    }
    void mouseDrag(const MouseEvent &e) override {
        if (playingKey)
            proc.mouseKey = keyAt(pt(e));
        if (dragId >= 0) {
            float v =
                startVal - e.getDistanceFromDragStartY() / (zoom() * (e.mods.isShiftDown() ? 1200.f : 160.f));
            auto &param = proc.param(dragId);
            proc.change(dragId, param.convertFrom0to1(jlimit(0.f, 1.f, v)), false);
        }
    }
    void endDrag() {
        if (dragId >= 0)
            proc.param(dragId).endChangeGesture();
        dragId = -1;
        if (playingKey)
            proc.mouseKey = -1;
        playingKey = false;
    }
    void mouseUp(const MouseEvent &) override { endDrag(); }
};
} // namespace
AudioProcessorEditor *Panaphill::createEditor() { return new Panel(*this); }
