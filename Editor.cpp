#include "Plugin.h"
#include "Studio.h"
#include "Console.h"
#include "AndazArt.h"
#include "VitalisArt.h"
using namespace juce;
using namespace studio;
using namespace pan;
namespace {
constexpr int W = 1240, H = 686;
enum Action {
    PluginPage = 90, AboutPage,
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
    OrganDetail,
    AndazDetail,
    VitalisDetail,
    PedalPresets,
    Advanced, Dismiss, Learn, Forget, CancelLearn,
    Ignore,
    Group,
    Choice = 130,
    ModeRow = 140,
    TagItem = 150,
    PickOption = 160,
    Entries = 200
};
struct Hit {
    R r;
    int id;
    bool knob = false;
    int option = -1;
    bool onOrgan = false;
};

// All open editors share one decoded set. No file I/O or image decoding during painting.
struct AndazImages {
    Image body = ImageFileFormat::loadFrom(AndazArt::Andaz_png, AndazArt::Andaz_pngSize);
    Image down = ImageFileFormat::loadFrom(AndazArt::Pressed_png, AndazArt::Pressed_pngSize);
    Image lit = ImageFileFormat::loadFrom(AndazArt::Pilot_png, AndazArt::Pilot_pngSize);
    Image drive = ImageFileFormat::loadFrom(AndazArt::Fuzz_png, AndazArt::Fuzz_pngSize);
    Image tone = ImageFileFormat::loadFrom(AndazArt::Tone_png, AndazArt::Tone_pngSize);
    Image level = ImageFileFormat::loadFrom(AndazArt::Level_png, AndazArt::Level_pngSize);
};

struct VitalisImages {
    Image body = ImageFileFormat::loadFrom(VitalisArt::Vitalis_png, VitalisArt::Vitalis_pngSize);
    Image down = ImageFileFormat::loadFrom(VitalisArt::VPressed_png, VitalisArt::VPressed_pngSize);
    Image lamps = ImageFileFormat::loadFrom(VitalisArt::VLamps_png, VitalisArt::VLamps_pngSize);
    Image beat = lamps.getClippedImage({20, 328, 46, 46});
    Image dials[6] = {
        ImageFileFormat::loadFrom(VitalisArt::VBlend_png, VitalisArt::VBlend_pngSize),
        ImageFileFormat::loadFrom(VitalisArt::VTime_png, VitalisArt::VTime_pngSize),
        ImageFileFormat::loadFrom(VitalisArt::VDamping_png, VitalisArt::VDamping_pngSize),
        ImageFileFormat::loadFrom(VitalisArt::VFeedback_png, VitalisArt::VFeedback_pngSize),
        ImageFileFormat::loadFrom(VitalisArt::VPre_png, VitalisArt::VPre_pngSize),
        ImageFileFormat::loadFrom(VitalisArt::VMode_png, VitalisArt::VMode_pngSize)};
};

class Panel final : public AudioProcessorEditor, private Timer {
    Panaphill &proc;
    SharedResourcePointer<Roboto> fontResource;
    SharedResourcePointer<StampedMark> markArt;
    bool about = false, overOrgan = false, draggingOrgan = false;
    SharedResourcePointer<AndazImages> art;
    SharedResourcePointer<VitalisImages> verb;
    console_ui::Console console;
    Image vitalisImage;
    std::array<int, 9> vitalisState{};
    int pressed = -1;
    double pressedAt = 0;
    bool momentary = false, beat = false;
    bool advanced = false, midiMenu = false;
    static constexpr float rackShift = 51;
    int menuId = -1, pendingLearn = -1;
    Pt menuPos;
    double fuzzRelease = 0;
    Image pedalImage;
    std::array<int, 5> pedalState{{-1, -1, -1, -1, -1}};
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
        if (id == Info) about = false;
        overOrgan = false;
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
        if (k == KeyPress::escapeKey) {
            if (menuId >= 0) { closeMenu(); return true; }
            if (pendingLearn >= 0) { cancelLearn(); return true; }
            if (!overlay && advanced) { advanced=false; stage(0); return true; }
        }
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
    void cancelLearn() {
        proc.learn(-1);
        pendingLearn=-1;
        repaint();
    }
    void timerCallback() override {
        if (pendingLearn >= 0 && proc.learning() < 0) {
            int cc=proc.assignment(pendingLearn);
            if (cc >= 0) flash(String(spec[pendingLearn].name)+"    /    MIDI CC "+String(cc));
            pendingLearn=-1;
            repaint();
        }
        if (fuzzRelease && now() >= fuzzRelease) {
            fuzzRelease=0;
            repaint();
        }
        if (pressed == Tap && !momentary && now() - pressedAt >= 350 && proc.value(Freeze) < .5f) {
            momentary = true;
            proc.change(Freeze, 1);
        }
        bool meterChanged = false;
        for (int i = 0; i < 2; ++i) {
            float peak = std::max(meters[i] * .92736f, proc.peaks[i].exchange(0));
            if (peak < .0001f)
                peak = 0;
            meterChanged |= meters[i] != peak;
            meters[i] = peak;
        }
        peakDb = Decibels::gainToDecibels(std::max(meters[0], meters[1]), -80.f);
        bool expired = statusUntil != 0 && now() >= statusUntil;
        if (expired)
            statusUntil = 0;
        uint64_t held = proc.held.load();
        const int mouse = proc.mouseKey.load();
        if (mouse >= 36 && mouse <= 84)
            held |= uint64_t(1) << (mouse - 36);
        const bool moved = console.advance(held, proc.attacks.exchange(0));
        if (moved || expired || beat != beatOn(now()) || values != proc.snapshot() ||
            displayedNotes != proc.notes.load() || drawnName != proc.name())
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
        if (auto choices = options(id))
            return choices[int(values[id])];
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
        if (caption.isNotEmpty())
            label(g, dragId == id ? readout(id) : caption, {x - r - 16, y + r + 5, 2 * r + 32, 19}, 13.8f, text);
    }
    int keyAt(Pt p) const {
        if (menuId>=0 || (pendingLearn>=0 && R(405,535,430,40).contains(p))) return -1;
        if (advanced && !overlay) return console.noteAt(p.translated(0,-rackShift),true);
        if (overlay != 0 && overlay != OrganDetail)
            return -1;
        return console.noteAt(p, overlay == OrganDetail);
    }

    String consoleHint(int id) const {
        if (id == OrganDetail)
            return "Click the lid for a closer view";
        for (auto sw : console_ui::switches)
            if (id == sw)
                return String(spec[id].name) + "    /    " + readout(id) + "    /    Upper off, lower on";
        if (id == Output)
            return "Selector    /    " + readout(id);
        if (id == Manual)
            return "Vox-chord    /    " + readout(id);
        if (id == pan::Expression)
            return "Volume    /    " + readout(id);
        if (id == Spring)
            return "Reverbeo    /    " + readout(id);
        if (id >= 0 && id < Count)
            return String(spec[id].name) + "    /    " + readout(id);
        return {};
    }
    void organ(Graphics &g, bool large) {
        const console_ui::View view(large);
        console.draw(g, large);
        if (!large && overlay)
            return;
        const auto firstHit = hits.size();
        hit(view.box(258, 65, 1788, 210), large ? Ignore : OrganDetail);
        hit(view.box(298, 310, 95, 153), OrganPower);
        for (int i = 0; i < 10; ++i) {
            float x = float(console_ui::left[i]), w = console_ui::right[i] - x;
            int id = console_ui::switches[i];
            hit(view.box(x, 317, w, 64), id, false, 0);
            hit(view.box(x, 381, w, 18), id);
            hit(view.box(x, 399, w, 61), id, false, 1);
        }
        for (int i = 0; i < 6; ++i)
            hit(view.box(console_ui::dialX[i] - 65, 310, 130, 148), console_ui::knobs[i], true);
        for (auto i = firstHit; i < hits.size(); ++i)
            hits[i].onOrgan = true;
    }
    void organZoom(Graphics &g) {
        hits.clear();
        rect(g, {0, 0, W, H}, Colours::black.withAlpha(.83f));
        hit({0, 0, W, H}, Close);
        hit({34, 128, 1172, 425}, Ignore);
        organ(g, true);
        button(g, {1155, 62, 40, 36}, "", Close);
        cross(g, {1175, 80}, hover == Close ? white : paper);
        const int focus = dragId >= 0 ? dragId : hover;
        String hint = consoleHint(focus);
        if (playingKey && proc.mouseKey.load() >= 36)
            hint = MidiMessage::getMidiNoteName(proc.mouseKey.load(), true, true, 4);
        if (hint.isEmpty())
            hint = "Upper button off    /    Lower button on    /    Drag dials or use the wheel";
        label(g, hint, {90, 574, 1060, 36}, 20, white);
    }

    // Composite at native resolution before scaling so fractional zoom cannot expose tile edges.
    void updateAndaz() {
        const auto frame = [&](int id) {
            return roundToInt(127.f * jlimit(0.f, 1.f, proc.param(id).getValue()));
        };
        const std::array<int, 5> state{{frame(Drive), frame(Tone), frame(Level), values[FuzzOn] > .5f,
                                         pressed==FuzzOn || now()<fuzzRelease}};
        if (state == pedalState)
            return;
        pedalState = state;
        pedalImage = art->body.createCopy();
        Graphics composite(pedalImage);
        auto drawFrame = [&](const Image &frames, int i, int x, int y) {
            composite.drawImage(frames, x, y, 112, 144, (i % 16) * 112, (i / 16) * 144, 112, 144);
        };
        drawFrame(art->drive, state[0], 134, 100);
        drawFrame(art->tone, state[1], 362, 100);
        drawFrame(art->level, state[2], 248, 288);
        if (state[4])
            composite.drawImageAt(art->down,216,602);
        if (state[3]) {
            composite.drawImageAt(art->lit, 96, 632);
            glow(composite, 152, 695, 48, rgb(0xff8a30).withAlpha(.38f));
        }
    }

    void andaz(Graphics &g, bool detail) {
        const float k = detail ? .65625f : .36f;
        const float cx = detail ? 620.f : 826.f, cy = detail ? 343.f : 350.f;
        const float left = cx - 304 * k, top = cy - 448 * k;
        auto box = [&](float x, float y, float w, float h) {
            return R(left + k * x, top + k * y, k * w, k * h);
        };
        Graphics::ScopedSaveState save(g);
        g.setOpacity(1.f);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(pedalImage, box(0, 0, 608, 896));
        if (!detail)
            hit(box(50, 48, 508, 800), AndazDetail);
        auto dial = [&](int id, int x, int y) {
            auto target = box(float(x - 14), float(y - 8), 140, 200);
            hit(target, id, true);
            if ((detail || !overlay) && (dragId == id || (hover == id && dragId < 0))) {
                R value(target.getCentreX() - 39, target.getY() - 25, 78, 23);
                rect(g, value, gray(16));
                label(g, readout(id), value, 14, white);
            }
        };
        dial(Drive, 134, 100);
        dial(Tone, 362, 100);
        dial(Level, 248, 288);
        hit(box(102, 624, 302, 220), FuzzOn);
        if (!detail && hover == AndazDetail && !overlay && dragId < 0) {
            rect(g, {778, 152, 96, 24}, gray(16));
            label(g, "ZOOM IN", {778, 152, 96, 24}, 13, white);
        }
    }
    void andazZoom(Graphics &g) {
        hits.clear();
        rect(g, {0, 0, W, H}, Colours::black.withAlpha(.76f));
        hit({0, 0, W, H}, Close);
        hit({450, 71, 340, 540}, Ignore);
        andaz(g, true);
        button(g, {817, 80, 40, 36}, "", Close);
        cross(g, {837, 98}, hover == Close ? white : paper);
    }
    inline static constexpr int dialIds[] = {Blend, pan::Time, Damping, Feedback, Predelay, Mode};
    inline static constexpr int dialX[] = {166, 308, 451, 592, 734, 874};
    inline static constexpr int lampY[] = {346, 375, 404, 434, 463, 492, 521, 550, 580};

    bool beatOn(double t) const {
        if (values[Freeze] > .5f || pressed == Tap || (lastTap > 0 && t - lastTap < 110))
            return true;
        // Don't strobe at audio-effect rates. Very short delays flash only on taps.
        const double period = values[Predelay];
        return values[SpaceOn] > .5f && values[Output] != 2 && period >= 350 &&
               std::fmod(t - lastTap, period) < 100;
    }

    void updateVitalis() {
        bool recalled = proc.name() == baseName;
        for (int id = Mode; id <= Predelay; ++id)
            recalled &= std::abs(values[id] - baseline[id]) <= .001f;
        const bool active = values[SpaceOn] > .5f && values[Output] != 2;
        std::array<int, 9> state{};
        for (int i = 0; i < 5; ++i)
            state[i] = roundToInt(127.f * jlimit(0.f, 1.f, proc.param(dialIds[i]).getValue()));
        state[5] = jlimit(0, 7, roundToInt(values[Mode]));
        state[6] = recalled;
        state[7] = active;
        state[8] = pressed;
        beat = beatOn(now());
        if (state == vitalisState && vitalisImage.isValid())
            return;
        vitalisState = state;
        vitalisImage = verb->body.createCopy();
        Graphics g(vitalisImage);
        for (int i = 0; i < 6; ++i) {
            const int index = state[i];
            g.drawImage(verb->dials[i], dialX[i] - 48, 158, 96, 96,
                        (index % 16) * 96, (index / 16) * 96, 96, 96);
        }
        if (pressed == Tap || pressed == SpaceOn) {
            const int x = (pressed == Tap ? 235 : 803) - 62;
            g.drawImage(verb->down, x, 596, 124, 132, x - 164, 18, 124, 132);
        }
        auto light = [&](int x, int y, int r, C colour) {
            g.setOpacity(1.f);
            g.drawImage(verb->lamps, x-r, y-r, 2*r, 2*r, x-r-354, y-r-304, 2*r, 2*r);
            glow(g, float(x), float(y), 2.f*r, colour.withAlpha(.46f));
        };
        light(661, lampY[state[5]], 13, rgb(0xffa51e));
        if (recalled)
            light(661, 580, 13, rgb(0x24ff80));
        if (active)
            light(644, 655, 23, rgb(0xff3527));
    }

    void vitalis(Graphics &g, bool detail) {
        const float k = detail ? .76f : .31f;
        const float cx = detail ? 620.f : 1077.f, cy = detail ? 343.f : 348.f;
        auto box = [&](float x, float y, float w, float h) {
            return R(cx + (x-519)*k, cy + (y-450)*k, k*w, k*h);
        };
        Graphics::ScopedSaveState save(g);
        g.setOpacity(1.f);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(vitalisImage, box(0, 0, 1038, 900));
        if (beat) {
            g.drawImage(verb->beat, box(374, 632, 46, 46));
            glow(g, cx + (397-519)*k, cy + (655-450)*k, 48*k, rgb(0x30ff75).withAlpha(.46f));
        }
        if (!detail && overlay)
            return;
        hit(box(80, 90, 878, 750), detail ? Ignore : VitalisDetail);
        const int focus = dragId >= 0 ? dragId : hover;
        String hint;
        for (int i = 0; i < 6; ++i) {
            int id = dialIds[i];
            hit(box(float(dialX[i]-68), 142, 136, 183), id, true);
            if (focus == id)
                hint = String(spec[id].name) + "    /    " + readout(id);
        }
        for (int i = 0; i < 8; ++i) {
            auto row = box(638, float(lampY[i])-14.6f, 205, 29.5f);
            hit(row, ModeRow+i);
            if (focus == ModeRow+i) {
                rect(g, row, Colours::white.withAlpha(.16f));
                hint = modes[i];
            }
        }
        hit(box(637, 565, 207, 32), PedalPresets);
        hit(box(808, 98, 134, 44), PedalPresets);
        hit(box(151, 601, 165, 163), Tap);
        hit(box(322, 610, 120, 74), Freeze);
        hit(box(602, 607, 287, 72), SpaceOn);
        hit(box(722, 679, 165, 85), SpaceOn);
        if (focus == VitalisDetail)
            hint = "Zoom in";
        else if (focus == PedalPresets)
            hint = "Browse presets";
        else if (focus == Tap || pressed == Tap) {
            hint = "Tap twice    /    Hold for infinite";
            if (values[Freeze] > .5f)
                hint = "Infinite hold";
            else if (lastTap > 0 && now() < statusUntil)
                hint = status;
        } else if (focus == Freeze)
            hint = values[Freeze] > .5f ? "Release infinite hold" : "Latch infinite hold";
        else if (focus == SpaceOn)
            hint = values[Output] == 2 ? "Stems    /    Bypassed"
                                       : vitalisState[7] ? "Reverb on" : "Bypass";
        if (hint.isNotEmpty()) {
            R bar(cx-127, cy-360*k-33, 254, 25);
            rect(g, bar, gray(16));
            label(g, hint.toUpperCase(), bar, 14, white);
        }
    }

    void vitalisZoom(Graphics &g) {
        hits.clear();
        rect(g, {0, 0, W, H}, Colours::black.withAlpha(.76f));
        hit({0, 0, W, H}, Close);
        vitalis(g, true);
        button(g, {981, 71, 40, 36}, "", Close);
        cross(g, {1001, 89}, hover == Close ? white : paper);
    }

    void pedals(Graphics &g) {
        andaz(g, false);
        vitalis(g, false);
    }
    bool edited() const {
        for (int i = 0; i < Count; ++i)
            if (std::abs(values[i] - baseline[i]) > .001f)
                return true;
        return false;
    }
    void drawAdvanced(Graphics &g) {
        rect(g, {0, 78, W, 511}, gray(19));
        // Align the enlarged console under the rack. Move its hit regions with the image.
        {
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(0, 309, W, 280);
            g.addTransform(AffineTransform::translation(0, rackShift));
            organ(g, true);
            for (auto &h : hits)
                h.r = h.r.translated(0, rackShift).getIntersection({0, 309, W, 280});
        }
        grad(g, {0, 78, W, 232}, gray(59), gray(37));
        rect(g, {0, 307, W, 3}, gray(13));
        divider(g, 327, 91, 201);
        divider(g, 789, 91, 201);
        auto heading = [&](String s, float x) {
            label(g, s, {x, 89, 205, 24}, 16, white, Justification::centredLeft, .075f);
        };
        auto caption = [&](String s, float x, float y, float w) {
            label(g, s, {x, y, w, 20}, 13, dim, Justification::centredLeft, .06f);
        };
        auto pickList = [&](R r, int id) {
            plate(g, r, hover == id ? 53 : 27, 38, true);
            label(g, readout(id), r.reduced(10, 0).withTrimmedRight(16), 15, paper,
                  Justification::centredLeft);
            arrow(g, r.getRight() - 15, r.getCentreY(), 0, dim, 4);
            hit(r, id);
        };
        heading("REGISTRATION", 22);
        button(g, {22, 122, 140, 34}, "AG7400   1961", Model, values[Model] < .5f, 0);
        button(g, {164, 122, 140, 34}, "AG7500   1963", Model, values[Model] > .5f, 1);
        caption("FOOTAGE", 22, 166, 160);
        caption("TIMBRE", 22, 231, 110);
        int focus = dragId >= 0 ? dragId : hover;
        if (focus >= Vox1 && focus <= Vox5)
            label(g, String(spec[focus].name).fromFirstOccurrenceOf("- ", false, false), {132, 230, 172, 20},
                  14, white, Justification::centredRight);
        constexpr const char *names[]{"I", "II", "III", "IV", "V"};
        for (int i = 0; i < 3; ++i)
            button(g, {22.f + 95 * i, 188, 92, 33}, String(8 >> i) + "'", Eight + i, values[Eight + i] > .5f);
        for (int i = 0; i < 5; ++i)
            button(g, {22.f + 57 * i, 253, 54, 35}, String("VOX ") + names[i], Vox1 + i,
                   values[Vox1 + i] > .5f);

        heading("ENVELOPE", 351);
        if (focus >= AttackMs && focus <= ReleaseMs)
            caption(String(spec[focus].name).toUpperCase(), 535, 91, 110);
        button(g, {651, 88, 115, 27}, values[EnvOn] > .5f ? "AMP ADSR" : "AMP GATE", EnvOn,
               values[EnvOn] > .5f);
        auto scope = [&](R r, const Path &trace) {
            plate(g, r, 22, 32, true);
            for (int i = 1; i < 8; i++) {
                float x = r.getX() + r.getWidth() * i / 8;
                line(g, x, r.getY() + 2, x, r.getBottom() - 2, gray(48));
            }
            line(g, r.getX() + 2, r.getCentreY(), r.getRight() - 2, r.getCentreY(), gray(55));
            g.setColour(paper);
            g.strokePath(trace, PathStrokeType(1.7f));
        };
        Path env;
        const float a = 371 + 36 * proc.param(AttackMs).getValue();
        const float d = a + 12 + 35 * proc.param(DecayMs).getValue();
        const float r = 509 - 35 * proc.param(ReleaseMs).getValue();
        const float s = 199 - .61f * values[SustainPct];
        env.startNewSubPath(359, 199);
        env.lineTo(a, 138);
        env.lineTo(d, s);
        env.lineTo(r, s);
        env.lineTo(521, 199);
        scope({351, 125, 179, 88}, env);
        for (auto pt : {Pt(a, 138), Pt(d, s), Pt(r, s)})
            dot(g, pt.x, pt.y, 2.8f, white);
        constexpr const char *stages[]{"A", "D", "S", "R"};
        for (int i = 0; i < 4; i++) {
            float x = 564.f + 58 * i;
            int id = AttackMs + i;
            label(g, stages[i], {x - 26, 119, 52, 19}, 14, dim);
            knob(g, x, 162, 17, id, "", white, paper);
            label(g, compactValue(id), {x - 28, 187, 56, 25}, 13, white);
        }
        heading("LFO 2", 813);
        Path wave;
        Modulation osc;
        for (int i = 0; i <= 138; i++) {
            osc.phase = float(i) / 139;
            float y = 169 - 29 * osc.waveform(int(values[LfoShape]));
            if (i == 0)
                wave.startNewSubPath(821, y);
            else
                wave.lineTo(821.f + i, y);
        }
        scope({813, 125, 155, 88}, wave);
        caption("RATE", 992, 118, 55);
        knob(g, 1009, 162, 17, LfoRate, "", white, paper);
        label(g, values[LfoSync] ? "SYNC" : compactValue(LfoRate), {970, 187, 78, 25}, 13, white);
        pickList({1050, 125, 166, 40}, LfoShape);
        pickList({1050, 172, 166, 41}, LfoSync);
        auto route = [&](float x, int id, String slot) {
            caption(slot, x, 221, 120);
            pickList({x, 246, 139, 38}, id);
            knob(g, x + 169, 260, 15, id + 1, "", white, paper);
            label(g, compactValue(id + 1), {x + 139, 279, 60, 20}, 13, paper);
        };
        route(351, EnvDestA, "DESTINATION 1");
        route(566, EnvDestB, "DESTINATION 2");
        route(813, LfoDestA, "DESTINATION 1");
        route(1024, LfoDestB, "DESTINATION 2");
    }
    String compactValue(int id) const {
        float v = values[id];
        if (id == LfoRate)
            return String(v, 2) + " Hz";
        if (id == SustainPct || id >= EnvAmtA)
            return String(v, 0) + "%";
        return v >= 1000 ? String(v * .001f, 2) + " s" : String(v, v < 10 ? 1 : 0) + " ms";
    }

    // Draw popups in plugin coordinates, so hosts that embed editors don't need a new window.
    void drawMenu(Graphics &g) {
        if (pendingLearn >= 0) {
            plate(g, {405, 535, 430, 40}, 62, 35);
            label(g, "Move a MIDI control for " + String(spec[pendingLearn].name), {413, 535, 325, 40}, 16,
                  white);
            button(g, {740, 539, 90, 32}, "CANCEL", CancelLearn);
        }
        if (menuId < 0) {
            if (pendingLearn < 0 && (advanced || overlay) && now() < statusUntil &&
                status.contains("MIDI CC")) {
                plate(g, {450, 539, 340, 36}, 48, 32);
                label(g, status, {450, 539, 340, 36}, 16, white);
            }
            return;
        }
        int cc = proc.assignment(menuId);
        auto row = [&](int n) { return R(menuPos.x, menuPos.y + 33 * n, 207, 33); };
        hits.clear();
        hit({0, 0, W, H}, Dismiss);
        if (midiMenu) {
            plate(g, row(0), 29, 37, true);
            label(g, String(spec[menuId].name) + (cc >= 0 ? "   /   CC " + String(cc) : ""), row(0), 15,
                  white);
            button(g, row(1), "MIDI LEARN", Learn);
            button(g, row(2), "REMOVE ASSIGNMENT", Forget, false, -1, cc >= 0);
        } else {
            for (int i = 0; i <= int(spec[menuId].hi); i++)
                button(g, row(i), options(menuId)[i], PickOption + i, int(values[menuId]) == i);
        }
    }
    void showMenu(int id, Pt pos, bool midi) {
        proc.learn(-1);
        pendingLearn = -1;
        midiMenu = midi;
        menuId = id;
        float height = midi ? 99 : 33 * (1 + spec[id].hi);
        menuPos = {jlimit(4.f, W - 212.f, pos.x), jlimit(4.f, H - height - 4, pos.y)};
        hits.clear();
        repaint();
    }
    void closeMenu() {
        menuId = -1;
        hits.clear();
        repaint();
    }

    void bars(Graphics &g) {
        strip(g, {0, 0, W, 78});
        markArt->draw(g, {14, 10, 224, 56});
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
        divider(g, 980, 13, 50);
        button(g, {992, 17, 98, 42}, "ADVANCED", Advanced, advanced);
        button(g, {1093, 17, 82, 42}, "SETTINGS", Settings);
        button(g, {1178, 17, 48, 42}, "INFO", Info);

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

        if (!overlay && !advanced && !playingKey && menuId < 0 && pendingLearn < 0) {
            if (dragId >= 0 ? draggingOrgan : overOrgan)
                label(g, consoleHint(dragId >= 0 ? dragId : hover), {175, 536, 890, 32}, 16, paper,
                      Justification::centred, .045f);
            if (now() < statusUntil) {
                plate(g, {402, 90, 436, 32}, 48, 32);
                label(g, status, {410, 90, 420, 32}, 15, white);
            }
        }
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
            organ(g,false);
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
        int n = int(spec[Output].hi) + 1;
        for (int i = 0; i < n; ++i)
            button(g, {215.f, 620.f + (i - n) * 35, 168.f, 35}, routing[i], Choice + i,
                   int(values[Output]) == i);
    }

    void infoPage(Graphics &g) {
        markArt->draw(g, {337, 160, 188, 47});
        label(g, "v" JucePlugin_VersionString, {540, 168, 92, 33}, 16, dim, Justification::centredLeft);
        button(g, {655, 167, 95, 35}, "PLUGIN", PluginPage, !about);
        button(g, {752, 167, 92, 35}, "ABOUT", AboutPage, about);
        plate(g, {331, 222, 578, 296}, 34, 44, true);
        auto left = Justification::centredLeft;
        if (about) {
            // ASCII source avoids code-page conversions when the file is re-saved.
            const auto story = String::fromUTF8(
                u8"The plugin was made by Bar\u00e1th Mil\u00e1n 'Milti\u00e1d\u00e9sz' for his friend "
                u8"Beke Istv\u00e1n 'Bex' after his legendary Phillicorda used in his former "
                u8"band 'Ivan & The Parazol'. His instrument could be heard everyday "
                u8"then, and now too, because it is now in Henri Gonzo's hands, the "
                u8"leader of 'Fran Palermo' and 'Henri Gonzo \u00e9s a Pap\u00edrs\u00e1rk\u00e1nyok'.");
            g.setColour(paper);
            g.setFont(blackFont(20));
            g.drawMultiLineText(story, 358, 266, 524, left, 7.f);
            line(g, 358, 453, 882, 453, gray(87));
            label(g, "tulqaudio.hu, 2026", {358, 463, 524, 38}, 17, dim, left);
            return;
        }
        auto section = [&](float y, String heading, String first, String second) {
            label(g, heading, {357, y, 526, 20}, 14, dim, left, .085f);
            label(g, first, {357, y + 24, 526, 23}, 17, white, left);
            label(g, second, {357, y + 47, 526, 23}, 17, paper, left);
        };
        section(240, "INSTRUMENT", "Panaphill models the early Philips Philicorda. Its 49 keys share",
                "12 oscillators. Octave dividers generate the 8', 4' and 2' pitches.");
        section(332, "REGISTRATION", "Combine five Vox stops, vibrato and Reverbeo spring reverb.",
                "Open Advanced to switch models or shape the envelope and LFO.");
        section(424, "PEDALS & CONTROL", "Add grit with Andaz Fuzz and space with Vitalis Stereo Reverb.",
                "Right-click a knob for MIDI Learn. Shift-drag for fine adjustment.");
    }

    void modal(Graphics &g) {
        hits.clear();
        rect(g, {0, 0, W, H}, Colours::black.withAlpha(.62f));
        R box(310, 147, 620, 393);
        plate(g, box, 72, 48);
        button(g, {860, 167, 47, 35}, "", Close);
        cross(g, {884, 184}, white);
        if (overlay == Info) {
            infoPage(g);
        } else {
            label(g, "Instrument settings", {343, 163, 509, 44}, 26, white, Justification::centredLeft);
            knob(g, 411, 288, 34, Tune, "Tune", white, highlight);
            knob(g, 551, 288, 34, Age, "Spread", white, highlight);
            knob(g, 691, 288, 34, Contact, "Contact", white, highlight);
            knob(g, 831, 288, 34, Rate, "Vibrato rate", white, highlight);
            constexpr int options[]{Tune, Age, Contact, Rate};
            for (int i = 0; i < 4; i++)
                label(g,readout(options[i]),{342.f+140*i,349,138,26},17,dim);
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
        if (menuId>=0) {
            if (id == Learn) {
                pendingLearn=menuId;
                proc.learn(menuId);
            } else if (id == Forget) {
                proc.unassign(menuId);
            } else if (id>=PickOption && id<PickOption+7 && !midiMenu) {
                proc.change(menuId,float(id-PickOption));
            }
            closeMenu();
            return;
        }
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
        if (id >= ModeRow && id < ModeRow + 8) {
            proc.change(Mode, float(id - ModeRow));
            return;
        }
        if (id >= Choice) {
            proc.change(Output, float(id - Choice));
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
        case PluginPage:
        case AboutPage:
            about = id == AboutPage;
            break;
        case Advanced:
            advanced=!advanced;
            stage(0);
            break;
        case CancelLearn:
            cancelLearn();
            break;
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
        case Info:
        case Settings:
        case OrganDetail:
        case AndazDetail:
        case VitalisDetail:
            stage(id);
            break;
        case PedalPresets:
            stage(Bank);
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
            cancelLearn();
            proc.mouseKey = -1;
            proc.panic = true;
            proc.change(Freeze, 0);
            flash("All notes and tails cleared");
            break;
        default:
            if (id >= 0 && id < Count)
                proc.change(id, h.option >= 0 ? float(h.option) : float(proc.value(id) < .5f));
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
        proc.attacks.exchange(0);
        console.initialise(proc.held.load());
        startTimerHz(60);
    }
    ~Panel() override {
        proc.learn(-1);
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
        updateAndaz();
        updateVitalis();
        displayedNotes = proc.notes.load();
        drawnName = proc.name();
        hits.clear();
        console.update(values);
        if (advanced && overlay != OrganDetail)
            drawAdvanced(g);
        else {
            organ(g,false);
            pedals(g);
        }
        bars(g);
        switch (overlay) {
        case OrganDetail:
            organZoom(g);
            break;
        case VitalisDetail:
            vitalisZoom(g);
            break;
        case AndazDetail:
            andazZoom(g);
            break;
        case Bank:
            browser(g);
            break;
        case Remove:
        case Rename:
        case Save:
            prompt(g);
            break;
        case Output:
            choices(g);
            break;
        case Settings:
        case Info:
            modal(g);
            break;
        }
        drawMenu(g);
    }
    void mouseMove(const MouseEvent &e) override {
        auto pos = pt(e);
        auto h = at(pos);
        if (hover != h.id || overOrgan != h.onOrgan)
            repaint();
        overOrgan = h.onOrgan;
        hover = h.id;
        setMouseCursor(h.id == Master                    ? MouseCursor::LeftRightResizeCursor
                       : h.knob                          ? MouseCursor::UpDownResizeCursor
                       : h.id >= 0 || (keyAt(pos) != -1) ? MouseCursor::PointingHandCursor
                                                         : MouseCursor::NormalCursor);
    }
    void mouseExit(const MouseEvent &) override {
        overOrgan = false;
        hover = -1;
        repaint();
    }
    void mouseDown(const MouseEvent &e) override {
        auto pos = pt(e);
        auto h = at(pos);
        overOrgan = h.onOrgan;
        hover = h.id;
        if (e.mods.isPopupMenu()) {
            if (h.knob)
                showMenu(h.id, pos, true);
            else if (menuId >= 0)
                closeMenu();
            return;
        }
        if (menuId >= 0) {
            action(h, false);
            return;
        }
        if (h.id >= 0 && h.id < Count && options(h.id) && h.id != Model) {
            showMenu(h.id, h.r.getBottomLeft(), false);
            return;
        }
        if (const int note = keyAt(pos); note >= 0) {
            playingKey = true;
            proc.mouseKey = note;
            console.advance(proc.held.load() | (uint64_t(1) << (note - 36)), 0);
        } else if (h.id == Scroll && int(rows.size()) > page) {
            dragId = Scroll;
            int n = int(rows.size()) - page;
            float diff = (pos.y - listY - 2 - scrollTravel * scroll / n);
            if (diff < 0 || diff > page * rowHeight - 4 - scrollTravel)
                scroll = jlimit(0, n, scroll + (diff < 0 ? -page : page));
            scrollStart = scroll;
        } else if (h.id == Tap || h.id == SpaceOn || h.id == FuzzOn) {
            pressed = h.id;
            pressedAt = now();
            if (pressed == FuzzOn)
                fuzzRelease = pressedAt + 95;
            if (pressed != Tap)
                proc.change(pressed, float(proc.value(pressed) < .5f));
        } else if (h.knob) {
            if (e.getNumberOfClicks() > 1 && h.id != Manual && h.id != Output) {
                proc.change(h.id, spec[h.id].init);
                return;
            }
            draggingOrgan = h.onOrgan;
            dragId = h.id;
            startVal = proc.param(dragId).getValue();
            proc.param(dragId).beginChangeGesture();
            if (dragId == Master && std::abs(pos.x - 982 - 216 * startVal) > 14) {
                startVal = jlimit(0.f, 1.f, (pos.x - 982) / 216);
                proc.change(Master, proc.param(Master).convertFrom0to1(startVal), false);
            }
        } else if (h.id >= 0)
            action(h, e.getNumberOfClicks() > 1);
        else if ((overlay == Bank && pos.x > 362) || overlay == Output ||
                 ((overlay == Info || overlay == Settings) && !R(310, 147, 620, 393).contains(pos)))
            done();
        if (field.isVisible() && isShowing())
            field.grabKeyboardFocus();
        repaint();
    }
    void enableContour(int id) {
        if (id >= AttackMs && id <= ReleaseMs && proc.value(EnvOn) < .5f)
            proc.change(EnvOn,1);
        if (id==LfoRate && proc.value(LfoSync)>0) proc.change(LfoSync,0);
    }
    void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &wheel) override {
        const auto h = at(pt(e));
        if (h.knob && h.id != Master && wheel.deltaY != 0 && dragId < 0) {
            enableContour(h.id);
            auto &param = proc.param(h.id);
            float step = h.id == Mode                         ? 1.f / 7
                         : (h.id == Manual || h.id == Output) ? .5f
                         : e.mods.isShiftDown()               ? .002f
                                                              : .02f;
            float v = param.getValue() + (wheel.deltaY > 0 ? step : -step);
            proc.change(h.id, param.convertFrom0to1(jlimit(0.f, h.id == Output ? .5f : 1.f, v)));
            repaint();
            return;
        }
        if (overlay != Bank || showTags || pt(e).x > 362 || wheel.deltaY == 0)
            return;
        int n = std::max(1, roundToInt(std::abs(wheel.deltaY) * 12));
        scroll = jlimit(0, std::max(0, int(rows.size()) - page), scroll + (wheel.deltaY > 0 ? -n : n));
        repaint();
    }
    void mouseDrag(const MouseEvent &e) override {
        if (playingKey) {
            proc.mouseKey = keyAt(pt(e));
            repaint();
        }
        if (dragId == Scroll && scrollTravel > 0) {
            int n = std::max(0, int(rows.size()) - page);
            scroll = jlimit(
                0, n, scrollStart + roundToInt(e.getDistanceFromDragStartY() * n / (zoom() * scrollTravel)));
            repaint();
        } else if (dragId >= 0 && dragId < Count) {
            enableContour(dragId);
            float v = dragId == Master ? startVal + e.getDistanceFromDragStartX() /
                                                        (zoom() * (e.mods.isShiftDown() ? 1600.f : 216.f))
                                       : startVal - e.getDistanceFromDragStartY() /
                                                        (zoom() * (e.mods.isShiftDown() ? 1200.f : 160.f));
            auto &param = proc.param(dragId);
            proc.change(dragId, param.convertFrom0to1(jlimit(0.f, dragId == Output ? .5f : 1.f, v)), false);
            repaint();
        }
    }
    void endDrag() {
        if (momentary)
            proc.change(Freeze, 0);
        momentary = false;
        pressed = -1;
        if (dragId >= 0 && dragId < Count)
            proc.param(dragId).endChangeGesture();
        dragId = -1;
        draggingOrgan = false;
        if (playingKey)
            proc.mouseKey = -1;
        playingKey = false;
    }
    void mouseUp(const MouseEvent &e) override {
        if ((dragId==Output || dragId==Manual) && !e.mouseWasDraggedSinceMouseDown()) {
            int steps = dragId==Output ? 2 : 3;
            proc.change(dragId,float((roundToInt(proc.value(dragId))+1)%steps),false);
        }
        if (pressed == Tap) {
            if (momentary || now() - pressedAt >= 350) {
                lastTap = 0;
            } else {
                const double interval = pressedAt - lastTap;
                if (lastTap > 0 && interval >= 30 && interval <= 2000) {
                    proc.change(Predelay, float(interval));
                    flash("Pre-delay    /    " + String(interval, 0) + " ms");
                } else {
                    flash("Tap again within two seconds");
                }
                lastTap = pressedAt;
            }
        }
        const bool releasedKnob = dragId >= 0 && dragId < Count;
        endDrag();
        if (releasedKnob)
            mouseMove(e);
        repaint();
    }
};
} // namespace
AudioProcessorEditor *Panaphill::createEditor() { return new Panel(*this); }
