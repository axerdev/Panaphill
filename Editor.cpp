#include "Plugin.h"
#include "Studio.h"
using namespace juce;
using namespace studio;
using namespace pan;
namespace {
constexpr int W = 1240, H = 686;
enum Action {
    Prev = 100,
    Next,
    Bank,
    Save,
    Import,
    Rename,
    Settings,
    Info,
    Panic,
    Tap,
    Close,
    Mark,
    Starred,
    Remove,
    Confirm,
    Scroll,
    Locate,
    Tags,
    Group,
    Choice = 130,
    TagItem = 150,
    Entries = 200
};
struct Hit {
    R r;
    int id;
    bool knob = false;
    int option = -1;
};

class Panel final : public AudioProcessorEditor, private Timer {
    Panaphill &proc;
    SharedResourcePointer<Roboto> fontResource;
    Image room;
    std::vector<Hit> hits;
    Patch values{}, baseline{};
    float meters[2]{}, peakDb = -80;
    int dragId = -1, hover = -1, overlay = 0, baseIndex = 0;
    float startVal = 0;
    bool playingKey = false;
    String status, baseName, drawnName;
    double statusUntil = 0, lastTap = 0;
    File current;
    std::unique_ptr<FileChooser> chooser;
    static double now() { return juce::Time::getMillisecondCounterHiRes(); }
    static File folder() {
        return File::getSpecialLocation(File::userApplicationDataDirectory)
            .getChildFile("Panaphill")
            .getChildFile("Presets");
    }
    // Keys remain unambiguous when a user copy has a factory name.
    struct Entry {
        String title;
        File file;
        int index = -1;
        String tags;
        String key() const { return (index >= 0 ? "F:" : "U:") + title; }
    };
    struct Row {
        int entry;
        bool last;
    };
    inline static const StringArray categories{"ALL",  "ORGAN",   "SPLIT",   "CHORDS",
                                               "FUZZ", "VITALIS", "VIBRATO", "REVERBEO"};
    int tagIndex = 0;
    bool showTags = false;
    static String tagsFor(const Patch &patch) {
        StringArray tags;
        tags.add(categories[1 + int(patch[Manual])]);
        if (patch[FuzzOn] > .5f)
            tags.add("FUZZ");
        if (patch[SpaceOn] > .5f) {
            tags.add("VITALIS");
            tags.add(modes[int(patch[Mode])]);
        }
        if (patch[Vibrato] > .5f)
            tags.add("VIBRATO");
        if (patch[Reverbeo] > .5f)
            tags.add("REVERBEO");
        return tags.joinIntoString(" ");
    }
    std::vector<Entry> library;
    std::vector<Row> rows;
    StringArray stars;
    bool favoritesOnly = false, collapsed[2]{}, fromBrowser = false;
    int selected = -1, scroll = 0, scrollStart = 0;
    float scrollTravel = 0;
    static constexpr int page = 7, rowHeight = 36, listY = 419;
    struct Input : TextEditor {
        std::function<bool(const KeyPress &)> navigate;
        bool keyPressed(const KeyPress &k) override {
            return (navigate && navigate(k)) || TextEditor::keyPressed(k);
        }
    } field;
    String message;
    static File preferences() { return folder().getParentDirectory().getChildFile("Favorites.txt"); }
    String currentKey() const { return (current == File() ? "F:" : "U:") + proc.name(); }
    bool favorite(String k) const { return stars.contains(k); }
    void saveStars() {
        auto f = preferences();
        if (!f.getParentDirectory().createDirectory() || !f.replaceWithText(stars.joinIntoString("\n")))
            flash("Could not save favorites");
    }
    void refresh() {
        stars = StringArray::fromLines(preferences().loadFileAsString());
        library.clear();
        for (int i = 0; i < bankSize; ++i)
            library.push_back({presets[i], {}, i, tagsFor(factory(i))});
        auto files = folder().findChildFiles(File::findFiles, false, "*.panaphill");
        files.sort();
        for (auto &file : files) {
            Patch patch{};
            String tags;
            if (file.getSize() <= 65536 && Panaphill::decode(XmlDocument::parse(file).get(), patch))
                tags = tagsFor(patch);
            library.push_back({file.getFileNameWithoutExtension(), file, -1, tags});
        }
    }
    int currentEntry() const {
        auto key = currentKey();
        for (int i = 0; i < int(library.size()); ++i)
            if (library[i].key() == key)
                return i;
        return -1;
    }
    void reveal(int index) {
        for (int i = 0; i < int(rows.size()); ++i)
            if (index >= 0 && rows[i].entry == index)
                scroll = jlimit(std::max(0, i - page + 1), i, scroll);
    }
    void filter(bool focusFirst) {
        hits.clear();
        String term = field.getText().trim();
        rows.clear();
        for (int bank : {1, 0}) {
            bool added = false;
            for (int i = 0; i < int(library.size()); ++i) {
                auto &e = library[i];
                if ((e.index < 0) != bool(bank) ||
                    (!e.title.containsIgnoreCase(term) && !e.tags.containsIgnoreCase(term)) ||
                    (tagIndex != 0 && !e.tags.containsWholeWordIgnoreCase(categories[tagIndex])) ||
                    (favoritesOnly && !favorite(e.key())))
                    continue;
                if (!added)
                    rows.push_back({-1 - bank, false});
                added = true;
                if (!collapsed[bank] || term.isNotEmpty())
                    rows.push_back({i, false});
            }
            if (added)
                rows.back().last = true;
        }
        selected = -1;
        int currentId = currentEntry();
        for (auto &r : rows)
            if (r.entry >= 0 && (selected < 0 || (!focusFirst && currentId == r.entry)))
                selected = r.entry;
        scroll = 0;
        reveal(selected);
        repaint();
    }
    void mark(String key) {
        stars = StringArray::fromLines(preferences().loadFileAsString());
        if (favorite(key))
            stars.removeString(key);
        else
            stars.add(key);
        saveStars();
        if (overlay == Bank && favoritesOnly)
            filter(false);
        repaint();
    }
    void pick(int index) {
        if (!isPositiveAndBelow(index, int(library.size())))
            return;
        auto e = library[index];
        if (e.index >= 0)
            useFactory(e.index);
        else
            readFile(e.file, false);
        selected = index;
        reveal(index);
        repaint();
    }
    void advance(int direction) {
        if (overlay != Bank) {
            int i = currentEntry(), count = int(library.size());
            pick(i < 0 ? 0 : (i + direction + count) % count);
            return;
        }
        std::vector<int> matches;
        for (auto &r : rows)
            if (r.entry >= 0)
                matches.push_back(r.entry);
        if (matches.empty())
            return;
        int i = int(std::find(matches.begin(), matches.end(), selected) - matches.begin());
        int count = int(matches.size());
        if (selected != currentEntry() || i == count)
            pick(matches.front());
        else
            pick(matches[(i + direction + count) % count]);
    }
    void positionField() {
        if (!field.isVisible())
            return;
        auto r = overlay == Bank ? R(49, 47, 286, 33) : R(417, 315, 406, 38);
        field.setBounds((r * zoom()).toNearestInt());
        field.applyFontToAllText(blackFont((overlay == Bank ? 17.f : 19.f) * zoom()));
    }
    void stage(int id) {
        hits.clear();
        showTags = false;
        overlay = id;
        hover = -1;
        message.clear();
        bool search = id == Bank;
        bool edit = id == Save || id == Rename;
        field.setVisible(search || edit);
        setWantsKeyboardFocus(id != 0);
        if (id != 0 && !search && !edit && isShowing())
            grabKeyboardFocus();
        if (search || edit) {
            field.setText(search ? String() : proc.name(), false);
            field.setTextToShowWhenEmpty(search ? "Search presets" : "Preset name", gray(157));
            positionField();
            if (isShowing())
                field.grabKeyboardFocus();
            if (edit)
                field.selectAll();
            if (search) {
                refresh();
                filter(false);
            }
        }
        repaint();
    }
    void done() {
        stage(fromBrowser && (overlay == Save || overlay == Rename || overlay == Remove) ? Bank : 0);
    }
    void commitPreset() {
        auto old = current;
        auto oldKey = currentKey();
        bool removing = overlay == Remove;
        if (removing || overlay == Rename) {
            if (old == File() || old.getParentDirectory() != folder() || !old.existsAsFile()) {
                message = "User preset no longer available";
                return;
            }
        }
        if (removing) {
            if (!old.moveToTrash()) {
                message = "Could not move preset to trash";
                return;
            }
            current = File();
            proc.rename("Untitled");
        } else {
            auto name = field.getText().trim();
            if (name.isEmpty() || name == "." || name == ".." || name != File::createLegalFileName(name) ||
                name.endsWithChar('.') || name.containsAnyOf("/\\:")) {
                message = "Choose a valid preset name";
                return;
            }
            auto dest = folder().getChildFile(name + ".panaphill");
            if (dest != old && dest.exists()) {
                message = "Name already in use";
                return;
            }
            if (overlay == Rename) {
                if (old != dest && !old.moveFileTo(dest)) {
                    message = "Rename failed";
                    return;
                }
                current = dest;
                proc.rename(name);
            } else if (!writeFile(dest)) {
                message = "Save failed";
                return;
            }
        }
        if (removing || overlay == Rename) {
            stars = StringArray::fromLines(preferences().loadFileAsString());
            if (favorite(oldKey)) {
                stars.removeString(oldKey);
                if (!removing)
                    stars.addIfNotAlreadyThere(currentKey());
                saveStars();
            }
        }
        done();
    }
    bool shortcuts(const KeyPress &k) {
        if (!overlay)
            return false;
        repaint();
        if (k == KeyPress::escapeKey) {
            if (showTags)
                showTags = false;
            else
                done();
            return true;
        }
        if (overlay == Bank && (k == KeyPress::upKey || k == KeyPress::downKey)) {
            showTags = false;
            advance(k == KeyPress::downKey ? 1 : -1);
            return true;
        }
        if (k == KeyPress::returnKey) {
            if (overlay == Bank && selected >= 0) {
                pick(selected);
                stage(0);
            } else if (overlay == Save || overlay == Rename)
                commitPreset();
            return true;
        }
        return false;
    }
    bool keyPressed(const KeyPress &k) override { return shortcuts(k); }
    void initField() {
        addChildComponent(field);
        field.setInputRestrictions(64);
        field.setBorder(BorderSize<int>(0));
        field.setIndents(0, 0);
        field.setJustification(Justification::centredLeft);
        field.setPopupMenuEnabled(false);
        field.setColour(TextEditor::textColourId, white);
        field.setColour(TextEditor::highlightColourId, gray(128));
        field.setColour(TextEditor::highlightedTextColourId, white);
        field.setColour(CaretComponent::caretColourId, white);
        for (auto id : {TextEditor::backgroundColourId, TextEditor::outlineColourId,
                        TextEditor::focusedOutlineColourId, TextEditor::shadowColourId})
            field.setColour(id, Colours::transparentBlack);
        field.navigate = [this](auto &k) { return shortcuts(k); };
        field.onTextChange = [this] {
            if (overlay == Bank) {
                showTags = false;
                filter(true);
            } else {
                message.clear();
                repaint();
            }
        };
    }

    void flash(String s) {
        status = s;
        statusUntil = now() + 3400;
        repaint();
    }
    uint64_t displayedNotes = 0;
    void timerCallback() override {
        bool meterChanged = false;
        for (int i = 0; i < 2; ++i) {
            float peak = std::max(meters[i] * .86f, proc.peaks[i].exchange(0));
            if (peak < .0001f)
                peak = 0;
            meterChanged |= meters[i] != peak;
            meters[i] = peak;
        }
        peakDb = Decibels::gainToDecibels(std::max(meters[0], meters[1]), -80.f);
        bool expired = statusUntil != 0 && now() >= statusUntil;
        if (expired)
            statusUntil = 0;
        if (expired || values != proc.snapshot() || displayedNotes != proc.notes.load() ||
            drawnName != proc.name())
            repaint();
        else if (meterChanged && !overlay)
            repaint((R(420, 598, 512, 73) * zoom()).getSmallestIntegerContainer());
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
    void button(Graphics &g, R r, String s, int id, bool chosen = false, int option = -1,
                bool enabled = true) {
        bool over = hover == id && enabled;
        plate(g, r, chosen ? 247 : over ? 121 : 95, chosen ? 190 : over ? 91 : 73);
        label(g, s, r, 15.5f, !enabled ? gray(131) : chosen ? ink : white, Justification::centred, .012f);
        if (enabled)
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
        dot(g, x, y, r, gray(20));
        g.setGradientFill(ColourGradient(silver ? rgb(0xfff9e8) : gray(94), x, y - r,
                                         silver ? rgb(0xa6a39f) : gray(30), x, y + r, false));
        g.fillEllipse(x - r + 1, y - r + 1, 2 * r - 2, 2 * r - 2);
        dot(g, x, y, r - 3, silver ? rgb(0xe4ddca) : gray(39));
        line(g, x + std::sin(a) * r * .36f, y - std::cos(a) * r * .36f, x + std::sin(a) * r * .89f,
             y - std::cos(a) * r * .89f, silver ? ink : white, 2.4f);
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
        label(g, "PANAPHILL", {88, 174, 142, 36}, 23, ink, Justification::centredLeft);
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
        label(g, "ANDAZ", {745, 218, 162, 39}, 35, dark, Justification::centred);
        label(g, "F  U  Z  Z", {749, 253, 155, 22}, 17, dark);
        knob(g, 788, 310, 21, Drive, "Fuzz", dark, cream);
        knob(g, 864, 310, 21, Level, "Level", dark, cream);
        knob(g, 826, 380, 19, Tone, "Tone", dark, cream);
        led(g, 780, 444, values[FuzzOn] > .5f, rgb(0xffeb62));
        foot(g, 826, 444, FuzzOn, values[FuzzOn] > .5f ? "ON" : "BYPASS", dark);
        label(g, "VITALIS", {943, 165, 258, 47}, 42, paper, Justification::centred);
        label(g, "S T E R E O   R E V E R B", {943, 208, 258, 19}, 12.5f, lilac);
        int ids[] = {Blend, pan::Time, Damping, Feedback, Predelay};
        const char *names[] = {"Blend", "Time", "Tone", "Feedback", "Pre-delay"};
        for (int i = 0; i < 5; i++)
            knob(g, 987.f + 85 * (i % 3), 264.f + 78 * (i / 3), 20, ids[i], names[i], paper, lilac,
                 true);
        knob(g, 1157, 342, 20, Mode, "Mode", paper, lilac, true);
        R display(962, 391, 221, 28);
        rect(g, display, rgb(0x17142d));
        label(g, String("0") + String(1 + int(values[Mode])) + "    " + readout(Mode).toUpperCase(),
              display, 14.7f, lilac);
        arrow(g, 1165, 405, 0, paper, 4);
        hit(display, Mode);
        led(g, 970, 447, values[SpaceOn] > .5f, mint);
        foot(g, 1010, 447, SpaceOn, values[SpaceOn] > .5f ? "ON" : "BYPASS", paper);
        led(g, 1180, 447, values[Freeze] > .5f, coral);
        foot(g, 1137, 447, Tap, "TAP", paper);
        R hold(1054, 433, 44, 28);
        rect(g, hold, values[Freeze] > .5f ? coral : rgb(0x464064));
        label(g, "HOLD", hold, 12, values[Freeze] > .5f ? ink : paper);
        hit(hold, Freeze);
    }
    bool edited() const {
        for (int i = 0; i < Count; ++i)
            if (std::abs(values[i] - baseline[i]) > .001f)
                return true;
        return false;
    }
    void bars(Graphics &g) {
        strip(g, {0, 0, W, 78});
        logo(g);
        divider(g, 251, 13, 50);
        button(g, {274, 17, 44, 42}, "", Prev);
        arrow(g, 296, 38, 1, white, 6);
        button(g, {725, 17, 44, 42}, "", Next);
        arrow(g, 747, 38, -1, white, 6);
        R bank(320, 17, 403, 42);
        plate(g, bank, hover == Bank ? 55 : 34, 42, true);
        hit(bank, Bank);
        star(g, {344, 38}, favorite(currentKey()), hover == Mark ? white : dim);
        hit({322, 18, 44, 40}, Mark);
        label(g, proc.name() + (edited() ? " *" : ""), bank.reduced(45, 0), 20, white);
        arrow(g, 700, 38, 0, hover == Bank ? white : dim, 6);
        button(g, {787, 17, 85, 42}, "SAVE", Save);
        button(g, {875, 17, 95, 42}, "IMPORT", Import);
        divider(g, 992, 13, 50);
        button(g, {1016, 17, 118, 42}, "SETTINGS", Settings);
        button(g, {1137, 17, 79, 42}, "INFO", Info);

        strip(g, {0, 589, W, 97});
        plate(g, {23, 612, 153, 49}, 49, 54, true);
        rect(g, {36, 632, 9, 9}, proc.notes.load() != 0 ? white : gray(112));
        label(g, "MIDI", {48, 616, 45, 41}, 15, paper);
        button(g, {99, 619, 70, 35}, "PANIC", Panic);
        divider(g, 195, 605, 63);
        label(g, "OUTPUT", {216, 600, 154, 21}, 13, dim, Justification::centredLeft, .09f);
        button(g, {215, 624, 168, 39}, "", Output);
        label(g, readout(Output), {228, 624, 128, 39}, 17, white, Justification::centredLeft);
        arrow(g, 364, 644, 0, paper);
        divider(g, 404, 605, 63);

        int h = dragId >= 0 ? dragId : hover;
        String hint = now() < statusUntil   ? status
                      : h >= 0 && h < Count ? String(spec[h].name) + "    /    " + readout(h)
                      : values[Output] == 2
                          ? String("Dry / spring stems    /    Pedals bypassed")
                          : String("C2  -  C6     /     49 KEYS     /     ") + readout(Manual).toUpperCase();
        if (playingKey && proc.mouseKey.load() >= 36) {
            int note = proc.mouseKey.load();
            hint = String("Key    /    ") + MidiMessage::getMidiNoteName(note, true, true, 4);
            if (note >= 36 && note < 53 && values[Manual] == 2)
                hint += "    /    " + String(chordNames[note - 36]);
        }
        label(g, hint, {175, 536, 890, 32}, 16, paper, Justification::centred, .045f);
        plate(g, {425, 622, 500, 42}, 34, 39, true);
        for (int i = 0; i < 2; ++i) {
            float y = 630.f + 16 * i;
            label(g, i ? "R" : "L", {429, y - 4, 23, 18}, 13, dim);
            float db = Decibels::gainToDecibels(meters[i], -60.f);
            for (int j = 0; j < 60; ++j) {
                const int segmentDb = j - 60;
                const bool lit = db > segmentDb;
                const auto colour = segmentDb >= -3    ? rgb(lit ? 0xff5147 : 0x682f2c)
                                    : segmentDb >= -12 ? rgb(lit ? 0xffd442 : 0x615328)
                                                       : rgb(lit ? 0x50e57c : 0x255039);
                rect(g, {456.f + 6 * j, y, 5, 10}, colour);
            }
        }
        for (int i = 0; i <= 5; ++i) {
            float x = 456.f + 72 * i;
            rect(g, {x, 617, 1, 5}, dim);
            label(g, String(-60 + 12 * i), {x - 17, 599, 34, 18}, 13, dim);
        }
        divider(g, 828, 628, 30);
        label(g, peakDb < -79 ? "-inf" : String(peakDb, 1), {830, 622, 94, 42}, 21, white);
        label(g, "dBFS", {830, 599, 94, 20}, 13, dim);
        divider(g, 945, 605, 63);
        label(g, "MASTER", {967, 599, 126, 22}, 13, dim, Justification::centredLeft, .09f);
        label(g, readout(Master), {1100, 597, 114, 24}, 17, white, Justification::centredRight);
        R track(966, 624, 249, 39);
        plate(g, track, 46, 57, true);
        for (int i = 0; i <= 24; ++i)
            rect(g, {982.f + 9 * i, 629, 1, i % 4 == 0 ? 8.f : 4.f}, gray(147));
        float x = 982.f + 216 * proc.param(Master).getValue();
        rect(g, {981, 643, 219, 5}, gray(15));
        rect(g, {982, 644, x - 982, 3}, paper);
        rect(g, {x - 12, 627, 26, 34}, gray(19));
        grad(g, {x - 11, 628, 24, 31}, gray(167), white, 0, true);
        grad(g, {x + 1, 628, 12, 31}, gray(238), gray(137), 0, true);
        rect(g, {x, 628, 2, 31}, gray(28));
        hit(track.expanded(0, 6), Master, true);
    }

    void browser(Graphics &g) {
        hits.clear();
        rect(g, {0, 0, W, H}, Colours::black.withAlpha(.42f));
        grad(g, {362, 0, 20, H}, Colours::black.withAlpha(.5f), Colours::transparentBlack, 0, true);
        rect(g, {0, 0, 362, H}, gray(117));
        rect(g, {360, 0, 2, H}, gray(20));
        label(g, "PANAPHILL", {0, 0, 360, 44}, 17, white, Justification::centred, .05f);
        cross(g, {333, 22}, hover == Close ? white : paper);
        hit({311, 1, 44, 41}, Close);
        plate(g, {9, 44, 342, 39}, 34, 38, true);
        g.setColour(dim);
        g.drawEllipse(22, 56, 12, 12, 2);
        line(g, 32, 66, 38, 72, dim, 2);
        plate(g, {9, 90, 342, 131}, 83, 76);
        label(g, "PANAPHILL", {9, 92, 342, 24}, 15, dim);
        // A live miniature, rendered from the same artwork as the instrument.
        {
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(65, 117, 230, 66);
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.drawImage(room, 65, 117, 230, 66, 20, 125, 1200, 410);
            g.addTransform(AffineTransform::scale(230.f / 1200, 66.f / 410)
                               .translated(65 - 20 * 230.f / 1200, 117 - 125 * 66.f / 410));
            tabs(g);
            keyboard(g);
            pedals(g);
            hits.resize(1);
        }
        rect(g, {10, 188, 340, 2}, white);
        label(g, "PRESETS", {9, 190, 342, 30}, 16, white);
        plate(g, {9, 228, 342, 73}, 82, 76);
        arrow(g, 24, 248, showTags ? 2 : 0, hover == Tags ? white : dim);
        label(g, "TAGS", {37, 229, 100, 38}, 16, hover == Tags ? white : dim, Justification::centredLeft);
        hit({10, 229, 160, 38}, Tags);
        label(g, "FAVORITES", {210, 229, 100, 38}, 16, favoritesOnly || hover == Starred ? white : paper);
        star(g, {326, 248}, favoritesOnly, hover == Starred ? white : dim);
        hit({178, 229, 171, 38}, Starred);
        rect(g, {15, 267, 330, 3}, paper);
        label(g, categories[tagIndex], {15, 270, 330, 29}, 16, white);
        hit({10, 270, 340, 30}, Tags);
        plate(g, {9, 308, 342, 373}, 41, 47, true);
        plate(g, {16, 315, 328, 93}, 68, 62);
        for (int i = 0; i < 3; ++i)
            dot(g, 32.f + 7 * i, 337, 2, hover == Locate ? white : dim);
        hit({19, 318, 40, 37}, Locate);
        label(g, proc.name() + (edited() ? " *" : ""), {60, 316, 240, 41}, 18, white);
        star(g, {322, 337}, favorite(currentKey()), hover == Mark ? white : dim);
        hit({302, 318, 40, 37}, Mark);
        bool user = current != File();
        button(g, {23, 364, 100, 36}, "DELETE", Remove, false, -1, user);
        button(g, {130, 364, 100, 36}, "RENAME", Rename, false, -1, user);
        button(g, {237, 364, 100, 36}, "SAVE", Save);
        if (showTags) {
            for (int i = 0; i < categories.size(); ++i)
                button(g, {18.f + 163 * (i % 2), 317.f + 46 * (i / 2), 161, 44}, categories[i], TagItem + i,
                       i == tagIndex);
            return;
        }
        if (rows.empty())
            label(g, favoritesOnly ? "No matching favorites" : "No matching presets", {18, 438, 324, 34}, 17,
                  dim);
        for (int i = scroll; i < std::min(scroll + page, int(rows.size())); ++i) {
            auto row = rows[i];
            float y = float(listY + (i - scroll) * rowHeight);
            R r(17, y, 308, rowHeight);
            if (row.entry < 0) {
                int bank = -row.entry - 1;
                arrow(g, 32, y + 17, collapsed[bank] && field.isEmpty() ? -1 : 0, dim);
                label(g, bank ? "User" : "Factory", r.withTrimmedLeft(42), 17,
                      hover == Group + bank ? white : gray(170), Justification::centredLeft);
                hit(r, Group + bank);
                continue;
            }
            auto &e = library[row.entry];
            bool chosen = row.entry == selected;
            int id = Entries + 2 * row.entry;
            if (chosen || hover == id || hover == id + 1)
                rect(g, r.withTrimmedLeft(33), gray(chosen ? 84 : 62));
            rect(g, {32, y, 1, row.last ? 17.f : 36.f}, gray(94));
            rect(g, {32, y + 17, 20, 1}, gray(94));
            label(g, e.title, r.reduced(0, 1).withTrimmedLeft(42).withTrimmedRight(36), 16.7f,
                  chosen ? white : paper, Justification::centredLeft);
            hit(r, id);
            if (favorite(e.key()) || hover == id || hover == id + 1 || chosen)
                star(g, {308, y + 17}, favorite(e.key()), hover == id + 1 ? white : dim);
            hit({291, y, 34, 34}, id + 1);
        }
        int count = int(rows.size());
        if (count > page) {
            float h = float(rowHeight * page);
            plate(g, {330, listY, 13, h}, 34, 36, true);
            float thumb = std::max(21.f, (h - 4) * page / count);
            scrollTravel = h - 4 - thumb;
            plate(g, {331, listY + 2 + scrollTravel * scroll / (count - page), 11, thumb},
                  hover == Scroll ? 130 : 93, 72);
            hit({328, listY, 18, h}, Scroll);
        }
    }
    void prompt(Graphics &g) {
        hits.clear();
        rect(g, {0, 0, W, H}, Colours::black.withAlpha(.67f));
        plate(g, {385, 235, 470, 216}, 94, 65);
        bool del = overlay == Remove, rename = overlay == Rename;
        String verb = del ? "DELETE" : rename ? "RENAME" : "SAVE";
        label(g, verb + " PRESET", {400, 239, 440, 48}, 19, white);
        rect(g, {400, 287, 440, 2}, paper);
        plate(g, {404, 310, 432, 47}, 34, 39, true);
        if (del)
            label(g, proc.name(), {418, 312, 404, 42}, 19, white);
        label(g,
              message.isNotEmpty() ? message
              : del                ? "Move this preset to the trash?"
              : rename             ? "Rename the user preset"
              : current != File()  ? "Change the name to save a copy"
                                   : "Save in User presets",
              {404, 359, 432, 34}, 15, dim);
        button(g, {404, 395, 213, 40}, "CANCEL", Close);
        button(g, {623, 395, 213, 40}, verb, Confirm, true);
    }
    void choices(Graphics &g) {
        hits.clear();
        bool output = overlay == Output;
        float x = output ? 215.f : 962.f;
        int n = int(spec[overlay].hi) + 1;
        float y = (output ? 624.f : 391.f) - n * 35 - 4;
        for (int i = 0; i < n; ++i)
            button(g, {x, y + 35 * i, output ? 168.f : 221.f, 35}, output ? routing[i] : modes[i], Choice + i,
                   int(values[overlay]) == i);
    }

    void modal(Graphics &g) {
        hits.clear();
        rect(g, {0, 0, W, H}, Colours::black.withAlpha(.62f));
        R box(310, 147, 620, 393);
        plate(g, box, 72, 48);
        button(g, {860, 167, 47, 35}, "", Close);
        cross(g, {884, 184}, white);
        label(g, overlay == Info ? "Panaphill   /   " JucePlugin_VersionString : "Instrument settings",
              {343, 163, 509, 44}, 26, white, Justification::centredLeft);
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
                label(g, s, {345, float(y), 555, 30}, 16.6f, paper, Justification::centredLeft);
                y += 35;
            }
        } else {
            knob(g, 433, 288, 34, Tune, "Tune", white, highlight);
            knob(g, 621, 288, 34, Age, "Spread", white, highlight);
            knob(g, 809, 288, 34, Contact, "Contact", white, highlight);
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
                  Justification::centredLeft);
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
        refresh();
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
    void importFile() {
        folder().createDirectory();
        chooser = std::make_unique<FileChooser>("Import preset", folder(), "*.panaphill", true, false, this);
        chooser->launchAsync(FileBrowserComponent::canSelectFiles | FileBrowserComponent::openMode,
                             [safe = Component::SafePointer<Panel>(this)](const FileChooser &fc) {
                                 if (safe && fc.getResult() != File())
                                     safe->readFile(fc.getResult(), true);
                             });
    }
    void action(Hit h, bool eagerClose) {
        int id = h.id;
        if (id >= Entries) {
            int i = (id - Entries) / 2;
            if (i < int(library.size())) {
                if (id % 2)
                    mark(library[i].key());
                else {
                    pick(i);
                    if (eagerClose)
                        stage(0);
                }
            }
            return;
        }
        if (id >= TagItem) {
            tagIndex = id - TagItem;
            showTags = false;
            filter(false);
            return;
        }
        if (id >= Choice) {
            proc.change(overlay, float(id - Choice));
            stage(0);
            return;
        }
        if (id >= Group) {
            if (field.isEmpty()) {
                collapsed[id - Group] = !collapsed[id - Group];
                filter(false);
            }
            return;
        }
        switch (id) {
        case Prev:
        case Next:
            advance(id == Next ? 1 : -1);
            break;
        case Mark:
            mark(currentKey());
            break;
        case Tags:
            hits.clear();
            showTags = !showTags;
            break;
        case Starred:
            favoritesOnly = !favoritesOnly;
            showTags = false;
            filter(false);
            break;
        case Locate:
            if (folder().createDirectory())
                folder().startAsProcess();
            break;
        case Output:
            if (h.option >= 0) {
                proc.change(id, float(h.option));
                break;
            }
            [[fallthrough]];
        case Bank:
        case Mode:
        case Info:
        case Settings:
            stage(id);
            break;
        case Remove:
        case Save:
        case Rename:
            fromBrowser = overlay == Bank;
            stage(id);
            break;
        case Confirm:
            commitPreset();
            break;
        case Import:
            importFile();
            break;
        case Close:
            done();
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
        initField();
        refresh();
        baseline = p.snapshot();
        baseName = p.name();
        for (int i = 0; i < bankSize; i++)
            if (baseName == presets[i]) {
                baseIndex = i;
                baseline = factory(i);
            }
        auto possible = folder().getChildFile(File::createLegalFileName(baseName) + ".panaphill");
        if (possible.existsAsFile()) {
            Patch userPatch{};
            if (possible.getSize() <= 65536 &&
                Panaphill::decode(XmlDocument::parse(possible).get(), userPatch)) {
                if (baseName != presets[baseIndex] || p.snapshot() == userPatch) {
                    current = possible;
                    baseline = userPatch;
                }
            }
        }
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
    void resized() override {
        AudioProcessorEditor::resized();
        positionField();
    }
    void paint(Graphics &g) override {
        g.fillAll(gray(25));
        g.addTransform(AffineTransform::scale(zoom()));
        g.drawImageAt(room, 0, 0);
        values = proc.snapshot();
        displayedNotes = proc.notes.load();
        drawnName = proc.name();
        hits.clear();
        tabs(g);
        keyboard(g);
        pedals(g);
        bars(g);
        switch (overlay) {
        case Bank:
            browser(g);
            break;
        case Remove:
        case Rename:
        case Save:
            prompt(g);
            break;
        case Mode:
        case Output:
            choices(g);
            break;
        case Settings:
        case Info:
            modal(g);
            break;
        }
    }
    void mouseMove(const MouseEvent &e) override {
        auto pos = pt(e);
        auto h = at(pos);
        if (hover != h.id)
            repaint();
        hover = h.id;
        setMouseCursor(h.id == Master                                ? MouseCursor::LeftRightResizeCursor
                       : h.knob                                      ? MouseCursor::UpDownResizeCursor
                       : h.id >= 0 || (!overlay && keyAt(pos) != -1) ? MouseCursor::PointingHandCursor
                                                                     : MouseCursor::NormalCursor);
    }
    void mouseExit(const MouseEvent &) override {
        hover = -1;
        repaint();
    }
    void mouseDown(const MouseEvent &e) override {
        auto pos = pt(e);
        auto h = at(pos);
        if (h.id == Scroll && int(rows.size()) > page) {
            dragId = Scroll;
            int n = int(rows.size()) - page;
            float diff = (pos.y - listY - 2 - scrollTravel * scroll / n);
            if (diff < 0 || diff > page * rowHeight - 4 - scrollTravel)
                scroll = jlimit(0, n, scroll + (diff < 0 ? -page : page));
            scrollStart = scroll;
        } else if (h.knob) {
            if (e.getNumberOfClicks() > 1) {
                proc.change(h.id, spec[h.id].init);
                return;
            }
            dragId = h.id;
            startVal = proc.param(dragId).getValue();
            proc.param(dragId).beginChangeGesture();
            if (dragId == Master && std::abs(pos.x - 982 - 216 * startVal) > 14) {
                startVal = jlimit(0.f, 1.f, (pos.x - 982) / 216);
                proc.change(Master, proc.param(Master).convertFrom0to1(startVal), false);
            }
        } else if (h.id >= 0)
            action(h, e.getNumberOfClicks() > 1);
        else if (!overlay && keyAt(pos) >= 0) {
            playingKey = true;
            proc.mouseKey = keyAt(pos);
        } else if ((overlay == Bank && pos.x > 362) || overlay == Output || overlay == Mode ||
                   ((overlay == Info || overlay == Settings) && !R(310, 147, 620, 393).contains(pos)))
            done();
        if (field.isVisible() && isShowing())
            field.grabKeyboardFocus();
        repaint();
    }
    void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &wheel) override {
        if (overlay != Bank || showTags || pt(e).x > 362 || wheel.deltaY == 0)
            return;
        int n = std::max(1, roundToInt(std::abs(wheel.deltaY) * 12));
        scroll = jlimit(0, std::max(0, int(rows.size()) - page), scroll + (wheel.deltaY > 0 ? -n : n));
        repaint();
    }
    void mouseDrag(const MouseEvent &e) override {
        if (playingKey)
            proc.mouseKey = keyAt(pt(e));
        if (dragId == Scroll && scrollTravel > 0) {
            int n = std::max(0, int(rows.size()) - page);
            scroll = jlimit(
                0, n, scrollStart + roundToInt(e.getDistanceFromDragStartY() * n / (zoom() * scrollTravel)));
            repaint();
        } else if (dragId >= 0 && dragId < Count) {
            float v = dragId == Master ? startVal + e.getDistanceFromDragStartX() /
                                                        (zoom() * (e.mods.isShiftDown() ? 1600.f : 216.f))
                                       : startVal - e.getDistanceFromDragStartY() /
                                                        (zoom() * (e.mods.isShiftDown() ? 1200.f : 160.f));
            auto &param = proc.param(dragId);
            proc.change(dragId, param.convertFrom0to1(jlimit(0.f, 1.f, v)), false);
        }
    }
    void endDrag() {
        if (dragId >= 0 && dragId < Count)
            proc.param(dragId).endChangeGesture();
        dragId = -1;
        if (playingKey)
            proc.mouseKey = -1;
        playingKey = false;
    }
    void mouseUp(const MouseEvent &) override {
        endDrag();
        repaint();
    }
};
} // namespace
AudioProcessorEditor *Panaphill::createEditor() { return new Panel(*this); }
