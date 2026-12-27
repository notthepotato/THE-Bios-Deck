#include "presets.h"

#include <string.h>

const char presets_default[] =
    "# What the Deck's keys do, and your own PCs. The BIOS Deck app edits this for you.\r\n"
    "\r\n"
    "preset COPY\r\n"
    "  left  Ctrl+C\r\n"
    "  right Ctrl+V\r\n"
    "  knob  Ctrl+X\r\n"
    "\r\n"
    "preset WINDOWS\r\n"
    "  left  Ctrl+Shift+Esc\r\n"
    "  right Win+L\r\n"
    "  knob  Win+E\r\n"
    "\r\n"
    "preset LINUX\r\n"
    "  left  Ctrl+Alt+T\r\n"
    "  right Ctrl+Alt+Del\r\n"
    "\r\n"
    "end\r\n";

enum { CTRL = 1, SHIFT = 2, ALT = 4, WIN = 8, ALTGR = 0x40 };

static const struct { const char *name; uint8_t mods; } mod_names[] = {
    {"CTRL", CTRL}, {"SHIFT", SHIFT}, {"ALT", ALT}, {"WIN", WIN}, {"SUPER", WIN}, {"ALTGR", ALTGR}};

static const struct { const char *name; uint8_t key; } key_names[] = {
    {"ENTER", 0x28}, {"ESC", 0x29}, {"BACKSPACE", 0x2A}, {"TAB", 0x2B}, {"SPACE", 0x2C}, {"CAPSLOCK", 0x39},
    {"PRTSC", 0x46}, {"SCRLK", 0x47}, {"PAUSE", 0x48}, {"INS", 0x49}, {"HOME", 0x4A}, {"PGUP", 0x4B}, {"DEL", 0x4C},
    {"END", 0x4D}, {"PGDN", 0x4E}, {"RIGHT", 0x4F}, {"LEFT", 0x50}, {"DOWN", 0x51}, {"UP", 0x52}, {"MENU", 0x65}};

static char upper(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }

static bool same(const char *a, size_t n, const char *b) {
    for (size_t i = 0; i < n; i++)
        if (!b[i] || upper(a[i]) != b[i]) return false;
    return !b[n];
}

// The key of a character on a US keyboard
static bool of_char(char c, step_t *s) {
    // from key code 0x2D on, without and with Shift. 0x32 isn't on US keyboards
    static const char plain[] = "-=[]\\\n;'`,./", shifted[] = "_+{}|\n:\"~<>?", digits[] = ")!@#$%^&*(";
    const char *at;
    s->mods = 0;
    if (c >= 'a' && c <= 'z') s->key = (uint8_t)(c - 'a' + 4);
    else if (c >= 'A' && c <= 'Z') { s->key = (uint8_t)(c - 'A' + 4); s->mods = SHIFT; }
    else if (c == ' ') s->key = 0x2C;
    else if (c >= '0' && c <= '9') s->key = (uint8_t)(c == '0' ? 0x27 : c - '1' + 0x1E);
    else if (c > ' ' && (at = strchr(plain, c))) s->key = (uint8_t)(at - plain + 0x2D);
    else if (c > ' ' && (at = strchr(shifted, c))) { s->key = (uint8_t)(at - shifted + 0x2D); s->mods = SHIFT; }
    else if (c > ' ' && (at = strchr(digits, c))) { s->key = (uint8_t)(at == digits ? 0x27 : at - digits - 1 + 0x1E); s->mods = SHIFT; }
    else return false;
    return true;
}

static uint8_t key_code(const char *t, size_t n) {
    step_t s;
    if (n == 1 && of_char(*t, &s) && (!s.mods || (*t >= 'A' && *t <= 'Z'))) return s.key;   // C is c here, but ! needs Shift+1
    if ((n == 2 || n == 3) && upper(*t) == 'F' && t[1] >= '1' && t[1] <= '9') {
        int f = t[1] - '0';
        if (n == 3) f = t[2] >= '0' && t[2] <= '9' ? f * 10 + t[2] - '0' : 99;
        if (f <= 12) return (uint8_t)(0x3A + f - 1);
        if (f <= 24) return (uint8_t)(0x68 + f - 13);
    }
    for (size_t i = 0; i < sizeof key_names / sizeof *key_names; i++)
        if (same(t, n, key_names[i].name)) return key_names[i].key;
    return 0;
}

static const char *add(action_t *a, step_t s) {
    if (a->count == STEPS_MAX) return "too many keys";
    a->steps[a->count++] = s;
    return NULL;
}

// Ctrl+Shift+Esc "some text" Wait Enter
static const char *action(action_t *a, const char *t, size_t n) {
    size_t shown = n < sizeof a->label - 1 ? n : sizeof a->label - 1;
    memcpy(a->label, t, shown);
    a->label[shown] = 0;
    const char *end = t + n, *why;
    while (t < end) {
        if (*t == ' ' || *t == '\t') { t++; continue; }
        if (*t == '"') {
            for (t++; ; t++) {
                if (t == end) return "missing quote";
                if (*t == '"') break;
                if (*t == '\\' && t + 1 < end) t++;     // \" and two backslashes
                step_t s;
                if (!of_char(*t, &s)) return "can't type that";
                if ((why = add(a, s))) return why;
            }
            t++;
            continue;
        }
        const char *word = t;
        while (t < end && *t != ' ' && *t != '\t') t++;
        step_t s = {0, 0};
        if (!same(word, (size_t)(t - word), "WAIT")) {
            while (word < t) {
                const char *plus = word;
                while (plus < t && *plus != '+') plus++;
                size_t len = (size_t)(plus - word);
                uint8_t mod = 0;
                for (size_t i = 0; i < sizeof mod_names / sizeof *mod_names; i++)
                    if (same(word, len, mod_names[i].name)) mod = mod_names[i].mods;
                if (mod) s.mods |= mod;
                else if (plus != t || !(s.key = key_code(word, len))) return "unknown key";
                word = plus + 1;
                if (plus + 1 == t) return "unknown key";   // ends with a +
            }
        }
        if ((why = add(a, s))) return why;
    }
    return a->count ? NULL : "no key";
}

// The keys a PC's BIOS wants: only ones with a short name, so they fit the display
static const char *pc_keys(uint8_t out[MAX_KEYS], const char *t, size_t n) {
    const char *end = t + n;
    int count = 0;
    size_t wide = 5;   // "BIOS:"
    while (t < end) {
        if (*t == ' ' || *t == '\t') { t++; continue; }
        const char *word = t;
        while (t < end && *t != ' ' && *t != '\t') t++;
        uint8_t key = key_code(word, (size_t)(t - word));
        if (!key || *key_name(key) == '?') return "unknown key";
        if (count == MAX_KEYS) return "3 keys at most";
        out[count++] = key;
        wide += 1 + strlen(key_name(key));
    }
    if (wide > 16) return "too many keys";
    return count ? NULL : "no key";
}

static const char *name(char out[9], const char *t, size_t n) {
    if (!n) return "no name";
    if (n > 8) return "name: 8 letters";
    for (size_t i = 0; i < n; i++) {
        if (t[i] < ' ' || t[i] > '~') return "odd letter";
        out[i] = t[i];
    }
    return NULL;
}

int presets_parse(presets_t *p, const char *text, size_t length, const char **why) {
    memset(p, 0, sizeof *p);
    const char *end = text + length;
    preset_t *preset = NULL;
    brand_t *pc = NULL;
    *why = NULL;
    if (length >= 3 && !memcmp(text, "\xEF\xBB\xBF", 3)) text += 3;   // Notepad may put this in front
    int line = 1;
    for (; text < end; line++) {
        const char *t = text, *stop = t;
        while (stop < end && *stop != '\n') stop++;
        text = stop < end ? stop + 1 : end;
        while (stop > t && (stop[-1] == '\r' || stop[-1] == ' ' || stop[-1] == '\t')) stop--;
        while (t < stop && (*t == ' ' || *t == '\t')) t++;
        if (t == stop || *t == '#') continue;
        if (stop - t > LINE_MAX_CHARS) { *why = "line too long"; return line; }
        const char *word = t;
        while (t < stop && *t != ' ' && *t != '\t') t++;
        size_t n = (size_t)(t - word);
        while (t < stop && (*t == ' ' || *t == '\t')) t++;
        size_t rest = (size_t)(stop - t);

        // A PC with a key missing would tap nothing
        bool starts = same(word, n, "PRESET") || same(word, n, "PC") || same(word, n, "END");
        if (starts && pc && (!pc->setup[0] || !pc->menu[0])) { *why = "needs both keys"; return line; }
        if (same(word, n, "END")) return 0;
        if (same(word, n, "PRESET")) {
            if (p->preset_count == PRESETS_MAX) { *why = "16 presets max"; return line; }
            pc = NULL;
            preset = &p->presets[p->preset_count++];
            *why = name(preset->name, t, rest);
        } else if (same(word, n, "PC")) {
            if (p->pc_count == PCS_MAX) { *why = "8 PCs at most"; return line; }
            preset = NULL;
            pc = &p->pcs[p->pc_count];
            pc->name = p->pc_names[p->pc_count++];
            pc->models = "your own";
            *why = name(p->pc_names[p->pc_count - 1], t, rest);
        } else if (preset && (same(word, n, "LEFT") || same(word, n, "RIGHT") || same(word, n, "KNOB"))) {
            action_t *a = &preset->on[same(word, n, "LEFT") ? PRESS_LEFT : same(word, n, "RIGHT") ? PRESS_RIGHT : PRESS_KNOB];
            *why = a->count ? "is there twice" : action(a, t, rest);
        } else if (pc && (same(word, n, "BIOS") || same(word, n, "BOOT"))) {
            uint8_t *keys = same(word, n, "BIOS") ? pc->setup : pc->menu;
            *why = keys[0] ? "is there twice" : pc_keys(keys, t, rest);
        } else {
            *why = "unknown word";
        }
        if (*why) return line;
    }
    *why = "no \"end\" line";     // only half of it has arrived, perhaps
    return line;
}
