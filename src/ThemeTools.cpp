#include "ThemeTools.hpp"
#include "LevelBuilder.hpp"
#include <cctype>
#include <charconv>
#include <map>
#include <unordered_map>

namespace yfad {
namespace {
    constexpr std::string_view kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    constexpr std::string_view kPrefix = "AB1.";

    std::string pack(std::vector<uint8_t> const& bytes) {
        std::string out;
        uint32_t bits = 0;
        int have = 0;
        for (uint8_t b : bytes) {
            bits = bits << 8 | b;
            for (have += 8; have >= 6;) have -= 6, out += kLetters[bits >> have & 63];
        }
        if (have) out += kLetters[bits << (6 - have) & 63];
        return out;
    }

    std::optional<std::vector<uint8_t>> unpack(std::string_view text) {
        std::vector<uint8_t> out;
        uint32_t bits = 0;
        int have = 0;
        for (char c : text) {
            auto const v = kLetters.find(c);
            if (v == std::string_view::npos) return std::nullopt;
            bits = bits << 6 | static_cast<uint32_t>(v);
            if ((have += 6) >= 8) have -= 8, out.push_back(static_cast<uint8_t>(bits >> have));
        }
        return out;
    }

    uint16_t checkOf(std::vector<uint8_t> const& bytes, size_t count) {
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < count; ++i) h = (h ^ bytes[i]) * 16777619u;
        return static_cast<uint16_t>(h ^ h >> 16);
    }

    struct Hsv { float h, s, v; };
    Hsv toHsv(RGB c) {
        float const r = c.r / 255.f, g = c.g / 255.f, b = c.b / 255.f, high = std::max({r, g, b}), low = std::min({r, g, b}), d = high - low;
        float h = 0;
        if (d > 0) h = high == r ? std::fmod((g - b) / d + 6, 6.f) : high == g ? (b - r) / d + 2 : (r - g) / d + 4;
        return {h * 60, high > 0 ? d / high : 0, high};
    }
    RGB fromHsv(Hsv c) {
        float const h = std::fmod(c.h + 360, 360.f) / 60, d = c.v * c.s, x = d * (1 - std::abs(std::fmod(h, 2.f) - 1)), m = c.v - d;
        std::array<float, 3> v {};
        switch (static_cast<int>(h)) {
            case 0: v = {d, x, 0}; break;
            case 1: v = {x, d, 0}; break;
            case 2: v = {0, d, x}; break;
            case 3: v = {0, x, d}; break;
            case 4: v = {x, 0, d}; break;
            default: v = {d, 0, x};
        }
        auto byte = [&](float f) { return static_cast<uint8_t>(std::lround(std::clamp(f + m, 0.f, 1.f) * 255)); };
        return {byte(v[0]), byte(v[1]), byte(v[2])};
    }
    float light(RGB c) { return (0.3f * c.r + 0.59f * c.g + 0.11f * c.b) / 255; }
    float apart(RGB a, RGB b) { return (std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b)) / 765.f; }
    RGB blend(RGB a, RGB b, float t) {
        auto one = [t](uint8_t x, uint8_t y) { return static_cast<uint8_t>(std::lround(x + (y - x) * t)); };
        return {one(a.r, b.r), one(a.g, b.g), one(a.b, b.b)};
    }
}

    // -------------------------------------------------------------------- codes
    std::string themeToCode(GenerationConfig const& c) {
        std::vector<uint8_t> b {static_cast<uint8_t>(c.style)};
        auto color = [&](RGB v) { b.insert(b.end(), {v.r, v.g, v.b}); };
        for (auto v : c.palette.roles) color(v);
        color(c.palette.sky), color(c.palette.ground);
        for (float v : {c.density, c.detail, c.glow, c.background, c.randomness}) b.push_back(static_cast<uint8_t>(std::clamp(v, 0.f, 200.f)));
        b.push_back(static_cast<uint8_t>(c.symmetry | c.levelColors << 1 | c.spikes << 2 | c.particles << 3 | c.blocks3D << 4 | c.lowDetail << 5 | c.custom << 6));
        for (char ch : c.name.substr(0, 24)) b.push_back(static_cast<uint8_t>(ch));
        auto const check = checkOf(b, b.size());
        b.push_back(static_cast<uint8_t>(check >> 8)), b.push_back(static_cast<uint8_t>(check));
        return std::string(kPrefix) + pack(b);
    }

    std::optional<GenerationConfig> themeFromCode(std::string_view text) {
        // People copy the words around it as well.
        auto const start = text.find(kPrefix);
        if (start == std::string_view::npos) return std::nullopt;
        text.remove_prefix(start + kPrefix.size());
        text = text.substr(0, text.find_first_not_of(kLetters));
        auto const bytes = unpack(text);
        constexpr size_t fixed = 1 + 30 + 5 + 1;
        if (!bytes || bytes->size() < fixed + 2 || bytes->size() > fixed + 2 + 24) return std::nullopt;
        auto const& b = *bytes;
        size_t const end = b.size() - 2;
        if (checkOf(b, end) != (b[end] << 8 | b[end + 1]) || b[0] >= kBuiltinStyles) return std::nullopt;
        auto c = GenerationConfig::forStyle(b[0]);
        size_t at = 1;
        auto color = [&](RGB& v) { v = {b[at], b[at + 1], b[at + 2]}, at += 3; };
        for (auto& v : c.palette.roles) color(v);
        color(c.palette.sky), color(c.palette.ground);
        for (auto [value, most] : {std::pair {&c.density, 100.f}, {&c.detail, 200.f}, {&c.glow, 100.f}, {&c.background, 100.f}, {&c.randomness, 100.f}}) *value = std::min(static_cast<float>(b[at++]), most);
        uint8_t const flags = b[at++];
        c.symmetry = flags & 1, c.levelColors = flags & 2, c.spikes = flags & 4, c.particles = flags & 8, c.blocks3D = flags & 16, c.lowDetail = flags & 32, c.custom = flags & 64;
        std::string name;
        for (; at < end; ++at) if (b[at] >= 32 && b[at] < 127) name += static_cast<char>(b[at]);
        if (!name.empty()) c.name = name;
        return c;
    }

    // -------------------------------------------------------------------- a description
    namespace {
        struct Word { char const* start; char const* style; };
        // The start of a word is enough: "ice" also finds "icy" through its own line, "vuur" finds "vuurzee".
        constexpr Word kThemes[] {
            {"modern", "modern"}, {"strak", "modern"}, {"clean", "modern"}, {"glow", "glow"}, {"gloed", "glow"}, {"gloei", "glow"}, {"minimal", "minimal"}, {"simpel", "minimal"}, {"simple", "minimal"},
            {"tech", "tech"}, {"circuit", "tech"}, {"computer", "tech"}, {"neon", "neon"}, {"disco", "neon"}, {"party", "neon"}, {"feest", "neon"},
            {"hell", "hell"}, {"hel", "hell"}, {"demon", "hell"}, {"duivel", "hell"}, {"devil", "hell"}, {"evil", "hell"}, {"fire", "fire"}, {"flame", "fire"}, {"vuur", "fire"}, {"vlam", "fire"}, {"lava", "fire"}, {"vulkaan", "fire"}, {"volcano", "fire"}, {"hot", "fire"}, {"heet", "fire"},
            {"ice", "ice"}, {"icy", "ice"}, {"ijs", "ice"}, {"snow", "ice"}, {"sneeuw", "ice"}, {"frozen", "ice"}, {"frost", "ice"}, {"bevroren", "ice"}, {"cold", "ice"}, {"koud", "ice"}, {"winter", "ice"},
            {"space", "space"}, {"ruimte", "space"}, {"galax", "space"}, {"star", "space"}, {"ster", "space"}, {"planet", "space"}, {"planeet", "space"}, {"moon", "space"}, {"maan", "space"}, {"cosmic", "space"},
            {"nature", "nature"}, {"natuur", "nature"}, {"forest", "nature"}, {"bos", "nature"}, {"grass", "nature"}, {"gras", "nature"}, {"tree", "nature"}, {"boom", "nature"}, {"bomen", "nature"}, {"garden", "nature"}, {"tuin", "nature"},
            {"cyber", "cyberpunk"}, {"futur", "cyberpunk"}, {"toekomst", "cyberpunk"}, {"city", "cyberpunk"}, {"stad", "cyberpunk"}, {"industr", "industrial"}, {"factory", "industrial"}, {"fabriek", "industrial"}, {"metal", "industrial"}, {"metaal", "industrial"},
            {"aqua", "aqua"}, {"water", "aqua"}, {"ocean", "aqua"}, {"oceaan", "aqua"}, {"sea", "aqua"}, {"zee", "aqua"}, {"underwater", "aqua"}, {"onderwater", "aqua"}, {"vis", "aqua"}, {"fish", "aqua"},
            {"candy", "candy"}, {"snoep", "candy"}, {"sweet", "candy"}, {"zoet", "candy"}, {"cute", "candy"}, {"schattig", "candy"}, {"halloween", "halloween"}, {"spook", "halloween"}, {"scary", "halloween"}, {"eng", "halloween"}, {"ghost", "halloween"}, {"horror", "halloween"}, {"pumpkin", "halloween"}, {"pompoen", "halloween"},
            {"christmas", "christmas"}, {"kerst", "christmas"}, {"xmas", "christmas"}, {"desert", "desert"}, {"woestijn", "desert"}, {"sand", "desert"}, {"zand", "desert"}, {"egypt", "desert"}, {"null", "null"}, {"void", "null"}, {"leegte", "null"}, {"nullscape", "nullscapes"}, {"liminal", "nullscapes"},
            {"nine", "nine-circles"}, {"circles", "nine-circles"}, {"cirkel", "nine-circles"}, {"fantasy", "final-fantasy"}, {"fantasie", "final-fantasy"}, {"magic", "final-fantasy"}, {"magisch", "final-fantasy"}, {"jungle", "jungle"}, {"oerwoud", "jungle"},
            {"castle", "castle"}, {"kasteel", "castle"}, {"knight", "castle"}, {"ridder", "castle"}, {"medieval", "castle"}, {"middeleeuw", "castle"}, {"crystal", "crystal-cave"}, {"kristal", "crystal-cave"}, {"cave", "crystal-cave"}, {"grot", "crystal-cave"}, {"gem", "crystal-cave"},
            {"sakura", "sakura"}, {"japan", "sakura"}, {"blossom", "sakura"}, {"bloesem", "sakura"}, {"bloem", "sakura"}, {"flower", "sakura"}, {"steampunk", "steampunk"}, {"clock", "steampunk"}, {"klok", "steampunk"}, {"gear", "steampunk"}, {"tandwiel", "steampunk"},
            {"arcade", "arcade"}, {"retro", "arcade"}, {"pixel", "arcade"}, {"8bit", "arcade"}, {"toxic", "toxic"}, {"giftig", "toxic"}, {"poison", "toxic"}, {"radio", "toxic"}, {"slime", "toxic"}, {"storm", "storm"}, {"rain", "storm"}, {"regen", "storm"}, {"thunder", "storm"}, {"onweer", "storm"}, {"bliksem", "storm"}, {"lightning", "storm"},
            {"cloud", "cloud-kingdom"}, {"wolk", "cloud-kingdom"}, {"heaven", "cloud-kingdom"}, {"hemel", "cloud-kingdom"}, {"angel", "cloud-kingdom"}, {"engel", "cloud-kingdom"}, {"circus", "circus"}, {"clown", "circus"}, {"slaughter", "slaughter"}, {"blood", "slaughter"}, {"bloed", "slaughter"}, {"bloody", "slaughter"},
            {"tidal", "tidal-wave"}, {"golf", "tidal-wave"}, {"tsunami", "tidal-wave"}, {"scuffed", "scuffed"}, {"lelijk", "scuffed"}, {"ugly", "scuffed"}, {"acheron", "acheron"}, {"gray", "acheron"}, {"grey", "acheron"}, {"grijs", "acheron"}, {"acu", "acu"}, {"rainbow", "acu"}, {"regenboog", "acu"}, {"colorful", "acu"}, {"colourful", "acu"}, {"kleurrijk", "acu"}
        };
        struct Form { char const* start; Mode mode; };
        constexpr Form kForms[] {
            {"cube", Mode::Cube}, {"kubus", Mode::Cube}, {"ship", Mode::Ship}, {"schip", Mode::Ship}, {"rocket", Mode::Ship}, {"raket", Mode::Ship}, {"ball", Mode::Ball}, {"bal", Mode::Ball}, {"ufo", Mode::Ufo}, {"wave", Mode::Wave},
            {"robot", Mode::Robot}, {"spider", Mode::Spider}, {"spin", Mode::Spider}, {"swing", Mode::Swing}, {"swingcopter", Mode::Swing}
        };
        struct Colour { char const* start; RGB color; };
        constexpr Colour kColours[] {
            {"red", {235, 40, 45}}, {"rood", {235, 40, 45}}, {"rode", {235, 40, 45}}, {"orange", {255, 135, 30}}, {"oranje", {255, 135, 30}}, {"yellow", {255, 220, 50}}, {"geel", {255, 220, 50}}, {"gele", {255, 220, 50}}, {"gold", {255, 200, 60}}, {"goud", {255, 200, 60}},
            {"green", {60, 215, 80}}, {"groen", {60, 215, 80}}, {"cyan", {40, 225, 235}}, {"turquoise", {40, 215, 200}}, {"turkoois", {40, 215, 200}}, {"blue", {50, 110, 255}}, {"blauw", {50, 110, 255}}, {"purple", {165, 65, 255}}, {"violet", {165, 65, 255}}, {"paars", {165, 65, 255}},
            {"pink", {255, 90, 190}}, {"roze", {255, 90, 190}}, {"white", {245, 245, 250}}, {"wit", {245, 245, 250}}, {"black", {12, 12, 16}}, {"zwart", {12, 12, 16}}
        };
        struct Hard { char const* start; int difficulty; };
        constexpr Hard kHard[] {
            {"easy", 0}, {"makkelijk", 0}, {"gemakkelijk", 0}, {"normal", 1}, {"normaal", 1}, {"medium", 1}, {"hard", 2}, {"moeilijk", 3}, {"harder", 3}, {"difficult", 3}, {"insane", 4}, {"extreme", 9}, {"extreem", 9}, {"impossible", 9}, {"onmogelijk", 9}
        };
        bool begins(std::string const& word, std::string_view start) {
            // Short ones must be the whole word: "ice" is not in "icebox", and "hel" is not "help".
            return start.size() < 5 ? word == start || (word.size() == start.size() + 1 && word.starts_with(start) && std::string_view("sen").find(word.back()) != std::string_view::npos && start != "hel") : word.starts_with(start);
        }
    }

    namespace {
        constexpr std::pair<char const*, char const*> kAlso[] {
#include "DescribeWords.inc"
        };
        /// The words that describe() itself looks for, besides the tables
        constexpr char const* kMoods[] {"dark", "donker", "somber", "gloomy", "bright", "licht", "helder", "vrolijk", "happy", "light", "fast", "snel", "snelle", "quick", "speed", "slow", "rustig", "calm", "relax", "chill", "langzaam", "short", "kort", "korte", "long", "lang", "lange",
            "detailed", "detail", "details", "gedetailleerd", "ultra", "insanely", "super", "minimal", "minimaal", "simple", "simpel", "leeg", "empty", "busy", "druk", "drukke", "chaos", "chaotisch", "full", "vol", "glow", "glowing", "gloed", "gloeiend", "shiny",
            "3d", "diepte", "depth", "mobile", "mobiel", "telefoon", "phone", "lowdetail", "lag", "boss", "background", "achtergrond", "particle", "deeltjes"};
        /// Common words that look like one of ours but are not
        constexpr std::string_view kPlain[] {"level", "levels", "theme", "thema", "block", "blocks", "blokken", "while", "where", "there", "these", "those", "zoals", "graag", "maken", "maak", "alles", "alleen", "later", "water", "with", "wordt", "worden", "heel", "erg", "echt", "gamemode", "gamemodes", "modes", "minuten", "minutes", "seconds", "seconden", "minute", "minuut", "second", "seconde", "please", "every", "about", "would", "could", "should", "style", "stijl", "great", "place", "start", "stuff", "something", "things", "other"};

        /// One letter wrong, missing, extra, or two swapped
        bool almost(std::string_view a, std::string_view b) {
            if (a.size() > b.size()) std::swap(a, b);
            if (b.size() - a.size() > 1 || a.empty() || a[0] != b[0]) return false;
            size_t i = 0;
            while (i < a.size() && a[i] == b[i]) ++i;
            if (a.size() < b.size()) return a.substr(i) == b.substr(i + 1);
            if (i == a.size() || a.substr(i + 1) == b.substr(i + 1)) return true;
            return i + 1 < a.size() && a[i] == b[i + 1] && a[i + 1] == b[i] && a.substr(i + 2) == b.substr(i + 2);
        }
        bool known(std::string const& w) {
            auto starts = [&](auto const& e) { return begins(w, e.start); };
            return std::any_of(std::begin(kThemes), std::end(kThemes), starts) || std::any_of(std::begin(kColours), std::end(kColours), starts) || std::any_of(std::begin(kForms), std::end(kForms), starts)
                || std::any_of(std::begin(kHard), std::end(kHard), [&](Hard const& h) { return w == h.start; }) || std::any_of(std::begin(kMoods), std::end(kMoods), [&](char const* m) { return begins(w, m); });
        }
        /// The word that is meant: itself, another word for the same, or the one with a letter wrong
        std::string meant(std::string const& w) {
            static auto const also = [] {
                std::unordered_map<std::string, std::string> m;
                for (auto const& [from, to] : kAlso) m.emplace(from, to);
                return m;
            }();
            if (auto it = also.find(w); it != also.end()) return it->second;
            if (known(w) || w.size() < 5 || std::isdigit(static_cast<unsigned char>(w[0])) || std::find(std::begin(kPlain), std::end(kPlain), w) != std::end(kPlain)) return w;
            for (auto const& e : kThemes) if (std::string_view(e.start).size() > 3 && almost(w, e.start)) return e.start;
            for (auto const& e : kColours) if (std::string_view(e.start).size() > 3 && almost(w, e.start)) return e.start;
            for (auto const& e : kForms) if (std::string_view(e.start).size() > 3 && almost(w, e.start)) return e.start;
            for (auto const& e : kHard) if (std::string_view(e.start).size() > 3 && almost(w, e.start)) return e.start;
            for (auto const* m : kMoods) if (std::string_view(m).size() > 3 && almost(w, m)) return m;
            std::string best;
            for (auto const& [from, to] : also) if (from.size() > 4 && almost(w, from) && (best.empty() || to < best)) best = to;  // the same one every time
            return best.empty() ? w : best;
        }
    }

    Described describe(std::string_view text, GenerationConfig const& now) {
        Described out;
        std::vector<std::string> words;
        std::string word;
        for (char ch : text) {
            auto const c = static_cast<unsigned char>(ch);
            if (std::isalnum(c)) word += static_cast<char>(std::tolower(c));
            else if (!word.empty()) words.push_back(std::move(word)), word.clear();
        }
        if (!word.empty()) words.push_back(word);
        auto const typed = words;  // what the player sees back
        for (auto& w : words) w = meant(w);

        auto is = [](std::string const& w, std::initializer_list<char const*> list) { return std::any_of(list.begin(), list.end(), [&](char const* s) { return begins(w, s); }); };
        std::map<int, int> score;
        std::vector<RGB> colors;
        auto c = now;
        c.custom = false, c.lowDetail = false, c.blocks3D = false;
        bool dark = false, bright = false, demon = false;
        int first = -1, fallback = -1;
        constexpr int allForms = (1 << kModeCount) - 1;
        int wanted = 0, banned = 0;
        // The gamemode a word is about, as a bit. "Tidal wave" is a theme.
        auto form = [&](size_t i) {
            if (words[i] == "wave" && i && words[i - 1] == "tidal") return 0;
            for (auto const& f : kForms) if (begins(words[i], f.start)) return 1 << static_cast<int>(f.mode);
            return 0;
        };
        for (size_t i = 0; i < words.size(); ++i) {
            auto const& w = words[i];
            // "not dark", "geen gloed": the next word does not count
            if (is(w, {"no", "not", "geen", "niet", "without", "zonder"})) {
                if (i + 1 < words.size() && form(i + 1)) {
                    // "no ball or ufo" is about both of them
                    std::string said = typed[i];
                    for (++i;; i += 2) {
                        banned |= form(i), said += " " + typed[i];
                        if (i + 2 >= words.size() || !form(i + 2) || !(words[i + 1] == "and" || words[i + 1] == "or" || words[i + 1] == "en" || words[i + 1] == "of")) break;
                        said += " " + typed[i + 1];
                    }
                    out.understood.push_back(said);
                    continue;
                }
                if (i + 1 < words.size()) {
                    if (is(words[i + 1], {"glow", "gloed", "gloei", "licht"})) c.glow = 0, out.understood.push_back(typed[i] + " " + typed[i + 1]);
                    if (words[i + 1] == "boss") out.boss = 0, out.understood.push_back(typed[i] + " " + typed[i + 1]);
                    if (is(words[i + 1], {"background", "achtergrond"})) c.background = 0, out.understood.push_back(typed[i] + " " + typed[i + 1]);
                    if (is(words[i + 1], {"particle", "deeltjes"})) c.particles = false, out.understood.push_back(typed[i] + " " + typed[i + 1]);
                }
                ++i;
                continue;
            }
            bool used = false;
            for (auto const& t : kThemes) if (begins(w, t.start)) {
                int const style = styleIndex(t.style);
                if (style < 0) continue;
                // "easy demon" is about how hard it is.
                if (w.starts_with("demon")) { demon = true, fallback = style, used = true; break; }
                score[style] += w == builtinStyles()[style].key ? 3 : 2;
                if (first < 0) first = style;
                used = true;
                break;
            }
            if (w == "boss" || w == "bosses") out.boss = 1, used = true;
            if (int const f = form(i)) wanted |= f, used = true;
            if ((w == "all" || w == "alle" || w == "every") && i + 1 < words.size() && is(words[i + 1], {"gamemode", "modes", "forms", "vormen", "mode"})) wanted = allForms, used = true;
            for (auto const& k : kColours) if (begins(w, k.start)) { colors.push_back(k.color), used = true; break; }
            for (auto const& h : kHard) if (w == h.start) { out.difficulty = h.difficulty, used = true; break; }
            if (is(w, {"dark", "donker", "somber", "gloomy"})) dark = used = true;
            if (is(w, {"bright", "licht", "helder", "vrolijk", "happy", "light"})) bright = used = true;
            if (is(w, {"fast", "snel", "snelle", "quick", "speed"})) { if (out.difficulty < 0) out.difficulty = 4; c.randomness = std::max(c.randomness, 60.f), used = true; }
            if (is(w, {"slow", "rustig", "calm", "relax", "chill", "langzaam"})) { if (out.difficulty < 0) out.difficulty = 1; c.density = 45, used = true; }
            if (is(w, {"short", "kort", "korte"})) out.seconds = 30, used = true;
            if (is(w, {"long", "lang", "lange"})) out.seconds = 120, used = true;
            if (is(w, {"detailed", "detail", "details", "gedetailleerd"})) c.detail = std::max(c.detail, 100.f), c.density = std::max(c.density, 80.f), used = true;
            if (is(w, {"ultra", "insanely", "super"})) c.detail = 200, used = true;
            if (is(w, {"minimal", "minimaal", "simple", "simpel", "leeg", "empty"})) c.detail = 25, c.density = 35, used = true;
            if (is(w, {"busy", "druk", "drukke", "chaos", "chaotisch", "full", "vol"})) c.density = 100, c.detail = std::max(c.detail, 90.f), used = true;
            if (is(w, {"glow", "glowing", "gloed", "gloeiend", "shiny"})) c.glow = 100, used = true;
            if (w == "3d" || is(w, {"diepte", "depth"})) c.blocks3D = used = true;
            if (is(w, {"mobile", "mobiel", "telefoon", "phone", "lowdetail", "lag"})) c.lowDetail = used = true;
            // "90 seconds", "2 minuten"
            int number = 0;
            if (auto r = std::from_chars(w.data(), w.data() + w.size(), number); r.ec == std::errc {} && r.ptr == w.data() + w.size() && i + 1 < words.size()) {
                if (words[i + 1].starts_with("sec")) out.seconds = std::clamp(number, 10, 300), used = true;
                if (words[i + 1].starts_with("min")) out.seconds = std::clamp(number, 1, 5) * 60, used = true;
            }
            if (used) out.understood.push_back(typed[i]);
        }
        // Without a gamemode there is no level, so then it does not count.
        out.modes = (wanted ? wanted : banned ? allForms : 0) & ~banned;
        if (demon && out.difficulty >= 0) {
            constexpr std::array demons {5, 6, 7, 7, 8, 5, 6, 7, 8, 9};
            out.difficulty = demons[static_cast<size_t>(out.difficulty)], fallback = -1;
        } else if (demon) out.difficulty = 6;

        // The theme with most words; the first one that was said wins a draw.
        int style = first, best = first < 0 ? 0 : score[first];
        for (auto [s, n] : score) if (n > best) style = s, best = n;
        if (style < 0) style = fallback;
        if (style < 0 && colors.empty() && !(dark || bright)) style = now.style;
        if (style < 0) {
            // Only a colour or a mood: the theme that looks like it most
            float lowest = 1e9f;
            for (int s = 0; s < kBuiltinStyles; ++s) {
                auto const& p = builtinStyles()[static_cast<size_t>(s)].palette;
                if (builtinStyles()[static_cast<size_t>(s)].key == "scuffed") continue;
                float d = dark ? light(p.sky) * 2 : bright ? (1 - light(p.sky)) * 2 : 0;
                for (auto k : colors) d += apart(k, p.sky) + apart(k, p.roles[static_cast<size_t>(Role::Glow)]) + apart(k, p.roles[static_cast<size_t>(Role::Detail)]);
                if (d < lowest) lowest = d, style = s;
            }
        }
        auto const fresh = GenerationConfig::forStyle(style);
        if (style != now.style || !out.understood.empty()) c.style = style, c.palette = fresh.palette, c.name = fresh.name, c.disabledObjects.clear();

        auto role = [&](Role r) -> RGB& { return c.palette.roles[static_cast<size_t>(r)]; };
        if (!colors.empty() || dark || bright) {
            c.custom = true;
            c.name = "My " + fresh.name;
        }
        if (!colors.empty()) {
            // The first colour is the light and the lines, the second one the details. The brightness of the theme stays.
            RGB const main = colors[0], second = colors.size() > 1 ? colors[1] : blend(main, {255, 255, 255}, 0.35f);
            auto like = [](RGB old, RGB want) {
                auto a = toHsv(old), b = toHsv(want);
                return fromHsv({b.h, b.s < 0.15f ? b.s : std::max(a.s, 0.45f) * std::min(1.f, b.s + 0.2f), b.v < 0.15f ? a.v * 0.35f : a.v});
            };
            for (auto r : {Role::Fill, Role::Tile, Role::BgA, Role::BgB}) role(r) = like(role(r), main);
            c.palette.sky = like(c.palette.sky, main), c.palette.ground = like(c.palette.ground, main);
            role(Role::Glow) = light(main) < 0.15f ? role(Role::Glow) : main;
            role(Role::Line) = blend(role(Role::Glow), {255, 255, 255}, 0.45f);
            role(Role::Detail) = light(second) < 0.15f ? blend(second, {255, 255, 255}, 0.2f) : second;
            role(Role::Accent) = blend(role(Role::Detail), {255, 255, 255}, 0.4f);
        }
        auto scale = [](RGB v, float most, float least) {
            auto h = toHsv(v);
            h.v = std::clamp(h.v, least, most);
            return fromHsv(h);
        };
        if (dark) {
            for (auto r : {Role::Fill, Role::Tile, Role::BgA}) role(r) = scale(role(r), 0.3f, 0);
            role(Role::BgB) = scale(role(Role::BgB), 0.45f, 0);
            c.palette.sky = scale(c.palette.sky, 0.2f, 0), c.palette.ground = scale(c.palette.ground, 0.15f, 0);
            role(Role::Line) = scale(role(Role::Line), 1, 0.75f);
        } else if (bright) {
            c.palette.sky = scale(c.palette.sky, 1, 0.8f), c.palette.ground = scale(c.palette.ground, 1, 0.55f);
            role(Role::BgA) = scale(role(Role::BgA), 1, 0.7f), role(Role::BgB) = scale(role(Role::BgB), 1, 0.8f);
        }
        out.config = std::move(c);
        return out;
    }

    // -------------------------------------------------------------------- the style of another level
    namespace {
        int number(std::string_view v) {
            int n = 0;
            std::from_chars(v.data(), v.data() + v.size(), n);
            return n;
        }
        /// Calls fn(key, value) for a list like "1,8,2,300" or "1_255_2_0"
        template <class Fn>
        void pairs(std::string_view text, char separator, Fn&& fn) {
            while (!text.empty()) {
                auto const a = text.find(separator);
                if (a == std::string_view::npos) return;
                auto const b = text.find(separator, a + 1);
                fn(text.substr(0, a), text.substr(a + 1, b == std::string_view::npos ? b : b - a - 1));
                if (b == std::string_view::npos) return;
                text.remove_prefix(b + 1);
            }
        }
    }

    std::optional<GenerationConfig> styleOfLevel(std::string_view level, GenerationConfig const& now) {
        auto const headEnd = level.find(';');
        if (headEnd == std::string_view::npos) return std::nullopt;
        struct Channel { RGB color; float opacity = 1; bool blending = false; int copy = 0; };
        std::map<int, Channel> channels;
        pairs(level.substr(0, headEnd), ',', [&](std::string_view key, std::string_view value) {
            if (key != "kS38") return;
            while (!value.empty()) {
                auto const end = value.find('|');
                Channel c;
                int id = 0;
                pairs(value.substr(0, end), '_', [&](std::string_view k, std::string_view v) {
                    switch (number(k)) {
                        case 1: c.color.r = static_cast<uint8_t>(number(v)); break;
                        case 2: c.color.g = static_cast<uint8_t>(number(v)); break;
                        case 3: c.color.b = static_cast<uint8_t>(number(v)); break;
                        case 5: c.blending = v == "1"; break;
                        case 6: id = number(v); break;
                        case 7: std::from_chars(v.data(), v.data() + v.size(), c.opacity); break;
                        case 9: c.copy = number(v); break;
                        default: break;
                    }
                });
                if (id > 0) channels[id] = c;
                if (end == std::string_view::npos) break;
                value.remove_prefix(end + 1);
            }
        });
        for (auto& [id, c] : channels) if (auto it = channels.find(c.copy); c.copy && it != channels.end()) c.color = it->second.color;

        // How often every colour is used
        std::map<int, double> uses;
        double objects = 0, shining = 0, lastX = 0;
        for (auto rest = level.substr(headEnd + 1); !rest.empty();) {
            auto const end = rest.find(';');
            int id = 0, base = 0, detail = 0;
            double x = 0, scale = 1;
            pairs(rest.substr(0, end), ',', [&](std::string_view k, std::string_view v) {
                switch (number(k)) {
                    case 1: id = number(v); break;
                    case 2: std::from_chars(v.data(), v.data() + v.size(), x); break;
                    case 21: base = number(v); break;
                    case 22: detail = number(v); break;
                    case 32: case 128: std::from_chars(v.data(), v.data() + v.size(), scale); break;
                    default: break;
                }
            });
            if (id > 0) {
                double const weight = std::clamp(std::abs(scale), 0.3, 4.0);
                ++objects;
                lastX = std::max(lastX, std::min(x, 1e6));
                uses[base ? base : 1004] += weight;
                if (detail) uses[detail] += weight * 0.6;
                shining += (id >= 1886 && id <= 1888) || id == 503 || id == 504 || id == 1011 || id == 1012 || id == 1013;
            }
            if (end == std::string_view::npos) break;
            rest.remove_prefix(end + 1);
        }

        struct Used { RGB color; double weight; bool blending; };
        std::vector<Used> found;
        for (auto const& [id, weight] : uses) {
            auto it = channels.find(id);
            if (it == channels.end() || it->second.opacity < 0.05f || id == 1000 || id == 1001 || id == 1009) continue;
            auto same = std::find_if(found.begin(), found.end(), [&](Used const& u) { return apart(u.color, it->second.color) < 0.05f; });
            if (same != found.end()) same->weight += weight, same->blending |= it->second.blending;
            else found.push_back({it->second.color, weight, it->second.blending});
        }
        if (objects < 20 || channels.empty() || found.empty()) return std::nullopt;
        std::sort(found.begin(), found.end(), [](Used const& l, Used const& r) { return l.weight > r.weight; });
        if (found.size() > 24) found.resize(24);
        double const heaviest = found[0].weight;

        auto pick = [&](auto&& value) {
            Used const* best = &found[0];
            double high = -1e9;
            for (auto const& u : found) if (double const v = value(u) + 0.35 * std::sqrt(u.weight / heaviest); v > high) high = v, best = &u;
            return best->color;
        };
        auto channel = [&](int id, RGB other) { auto it = channels.find(id); return it == channels.end() ? other : it->second.color; };
        Palette p;
        p.sky = channel(1000, {40, 60, 120});
        p.ground = channel(1001, blend(p.sky, {0, 0, 0}, 0.4f));
        RGB const fill = pick([](Used const& u) { return u.blending ? -1.0 : 1.0 - light(u.color); });
        RGB const glow = pick([](Used const& u) { auto h = toHsv(u.color); return h.s * h.v * 1.2 + u.blending * 0.3; });
        RGB const line = pick([&](Used const& u) { return light(u.color) + apart(u.color, fill) * 0.5; });
        RGB const detail = pick([&](Used const& u) { return apart(u.color, fill) + apart(u.color, line) + apart(u.color, glow) * 0.6; });
        auto role = [&](Role r) -> RGB& { return p.roles[static_cast<size_t>(r)]; };
        role(Role::Fill) = light(fill) > 0.45f ? blend(fill, {0, 0, 0}, 0.55f) : fill;
        role(Role::Line) = light(line) < light(role(Role::Fill)) + 0.35f ? blend(line, {255, 255, 255}, 0.65f) : line;
        role(Role::Glow) = light(glow) < 0.12f ? blend(p.sky, {255, 255, 255}, 0.4f) : glow;
        role(Role::Detail) = apart(detail, role(Role::Fill)) < 0.12f ? blend(role(Role::Glow), role(Role::Line), 0.4f) : detail;
        role(Role::Accent) = blend(role(Role::Detail), {255, 255, 255}, 0.4f);
        role(Role::Tile) = blend(role(Role::Fill), role(Role::Detail), 0.22f);
        role(Role::BgA) = blend(p.sky, role(Role::Fill), 0.35f);
        role(Role::BgB) = blend(p.sky, role(Role::Glow), 0.4f);

        // The shapes of the theme whose colours look most like it
        int style = 0;
        float lowest = 1e9f;
        for (int s = 0; s < kBuiltinStyles; ++s) {
            auto const& def = builtinStyles()[static_cast<size_t>(s)];
            if (def.key == "scuffed") continue;
            float d = apart(def.palette.sky, p.sky) * 1.5f;
            for (auto [r, w] : {std::pair {Role::Fill, 1.f}, {Role::Line, 0.8f}, {Role::Glow, 1.2f}, {Role::Detail, 0.8f}}) d += w * apart(def.palette.roles[static_cast<size_t>(r)], role(r));
            if (d < lowest) lowest = d, style = s;
        }
        auto c = now;
        auto const fresh = GenerationConfig::forStyle(style);
        c.style = style, c.palette = p, c.custom = true, c.name = fresh.name, c.disabledObjects.clear();
        // Objects per block of length: 3 is an empty level, 60 a very full one
        double const full = objects / std::max(20.0, lastX / 30);
        float const mood = static_cast<float>(std::clamp(std::log2(std::max(1.0, full)) / 6, 0.0, 1.0));
        c.density = std::round(30 + 65 * mood), c.detail = std::round(25 + 75 * mood);
        c.glow = std::round(static_cast<float>(std::clamp(25 + shining / objects * 500, 0.0, 100.0)));
        return c;
    }

    // -------------------------------------------------------------------- drops
    std::vector<Drop> findDrops(BeatMap const& beat, float seconds) {
        std::vector<Drop> out;
        auto const& e = beat.energy;
        if (!beat.found() || e.size() < 4) return out;
        struct Jump { size_t bar; float size; };
        std::vector<Jump> jumps;
        auto mean = [&](size_t a, size_t b) {
            float sum = 0;
            for (size_t i = a; i < b; ++i) sum += e[i];
            return b > a ? sum / static_cast<float>(b - a) : 0.f;
        };
        for (size_t b = 1; b < e.size(); ++b) {
            float const before = mean(b >= 3 ? b - 3 : 0, b), after = mean(b, std::min(e.size(), b + 4));
            float const size = after - before + 0.4f * (e[b] - e[b - 1]) + (b < beat.change.size() ? 0.2f * beat.change[b] : 0);
            if (after > 0.5f && e[b] > e[b - 1] && size > 0.18f) jumps.push_back({b, size});
        }
        std::sort(jumps.begin(), jumps.end(), [](Jump const& l, Jump const& r) { return l.size > r.size; });
        for (auto const& j : jumps) {
            auto const time = static_cast<float>(beat.at(static_cast<int>(j.bar) * 16));
            if (out.size() >= 4 || time < 2 || time > seconds - 2) continue;
            if (std::any_of(out.begin(), out.end(), [&](Drop const& d) { return std::abs(d.time - time) < 12; })) continue;
            size_t end = j.bar + 1;
            while (end < e.size() && end < j.bar + 8 && e[end] > 0.4f) ++end;
            out.push_back({time, std::min(seconds, static_cast<float>(beat.at(static_cast<int>(end) * 16))) - time});
        }
        std::sort(out.begin(), out.end(), [](Drop const& l, Drop const& r) { return l.time < r.time; });
        return out;
    }
}
