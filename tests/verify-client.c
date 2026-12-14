// Test a private Fcitx client only. No keys go to the compositor or other applications.
#include <fcitx-gclient/fcitxgclient.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xkbcommon/xkbcommon-keysyms.h>

static GString* output;
static char draft[512], highlighted[512];
static int caret;
static void preedit(FcitxGClient* client, GPtrArray* parts, gint position, gpointer data) {
    draft[0] = 0;
    for (guint i = 0; parts && i < parts->len; ++i) {
        FcitxGPreeditItem* item = g_ptr_array_index(parts, i);
        g_strlcat(draft, item->string, sizeof(draft));
    }
    caret = position;
}
static void panel(FcitxGClient* client, GPtrArray* text, gint cursor, GPtrArray* up,
                  GPtrArray* down, GPtrArray* choices, gint selected, gint layout, gboolean prev,
                  gboolean next, gpointer data) {
    highlighted[0] = 0;
    if (choices && selected >= 0 && (guint)selected < choices->len) {
        FcitxGCandidateItem* item = g_ptr_array_index(choices, selected);
        g_strlcpy(highlighted, item->candidate, sizeof(highlighted));
    }
}
static void committed(FcitxGClient* client, const char* text, gpointer data) {
    g_string_append(output, text);
}
static void tick(int ms) {
    gint64 end = g_get_monotonic_time() + ms * 1000;
    while (g_get_monotonic_time() < end) {
        while (g_main_context_iteration(NULL, FALSE)) {
        }
        g_usleep(1500);
    }
}
static int key(FcitxGClient* c, unsigned sym, unsigned code, unsigned mod, gboolean released) {
    return fcitx_g_client_process_key_sync(c, sym, code, mod, released,
                                           (guint32)(g_get_monotonic_time() / 1000));
}
static void toggle(FcitxGClient* c) {
    key(c, XKB_KEY_Alt_L, 64, 0, FALSE);
    key(c, XKB_KEY_Shift_L, 50, 8, FALSE);
    key(c, XKB_KEY_Shift_L, 50, 9, TRUE);
    key(c, XKB_KEY_Alt_L, 64, 8, TRUE);
    tick(50);
}
static void type(FcitxGClient* c, const char* s) {
    for (; *s; s++) {
        if (!key(c, *s, 0, 0, FALSE))
            g_string_append_c(output, *s);
        key(c, *s, 0, 0, TRUE);
    }
    tick(50);
}
static int draft_test(FcitxGClient* c) {
    size_t before = output->len;
    int bad = 0;
    const char* word = "2oleely";
    for (size_t i = 0; word[i]; ++i) {
        key(c, word[i], 0, 0, FALSE);
        key(c, word[i], 0, 0, TRUE);
        tick(8);
        bad |= strlen(draft) != i + 1 || strncmp(draft, word, i + 1) || caret != (int)i + 1;
        bad |= output->len != before;
    }
    tick(35);
    fprintf(stderr, "Draft [%s]  Highlighted [%s]\n", draft, highlighted);
    bad |= strcmp(highlighted, "قوليلي") != 0;
    key(c, XKB_KEY_BackSpace, 22, 0, FALSE);
    key(c, XKB_KEY_BackSpace, 22, 0, TRUE);
    tick(12);
    bad |= strcmp(draft, "2oleel") != 0 || caret != 6;
    type(c, "y");
    key(c, XKB_KEY_Tab, 23, 0, FALSE);
    key(c, XKB_KEY_Tab, 23, 0, TRUE);
    tick(25);
    bad |= strcmp(draft, word) != 0 || !highlighted[0] || !strcmp(highlighted, "قوليلي");
    bad |= output->len != before;
    key(c, XKB_KEY_Escape, 9, 0, FALSE);
    key(c, XKB_KEY_Escape, 9, 0, TRUE);
    tick(20);
    bad |= draft[0] || output->len != before;
    type(c, "SABA7");
    bad |= strcmp(draft, "SABA7") != 0 || strcmp(highlighted, "صباح") != 0;
    key(c, XKB_KEY_Escape, 9, 0, FALSE);
    key(c, XKB_KEY_Escape, 9, 0, TRUE);
    tick(20);
    if (bad)
        fprintf(stderr, "Latin draft regression\n");
    return bad;
}
static void numbers(FcitxGClient* c) {
    type(c, "2oleely 7aga so2al ");
    key(c, XKB_KEY_KP_2, 88, 16, FALSE);
    key(c, XKB_KEY_KP_2, 88, 16, TRUE);
    type(c, "olily 2olly 2ololy 4okran 8areeb abc123 12:30 ");
}
static int model_test(FcitxGClient* c) {
    tick(350);
    // The light profile currently gives عظمة here. Exercise a real difference
    // between profiles rather than testing a spelling shared by both.
    // Check the local worker via the active Fcitx engine, not a standalone model.
    size_t start = output->len;
    for (int n = 0; n < 3; ++n) {
        type(c, "3ezoma ");
        if (!strcmp(output->str + start, "عزومة "))
            break;
        if (n < 2) {
            g_string_truncate(output, start);
            tick(150);
        }
    }
    fprintf(stderr, "Active model probe [%s]\n", output->str + start);
    int failed = strcmp(output->str + start, "عزومة ") != 0;
    g_string_truncate(output, start);
    return failed;
}
int main(int argc, char** argv) {
    const char* lab = getenv("ARABIZI_LAB");
    if (!lab || !*lab || g_strcmp0(lab, getenv("XDG_RUNTIME_DIR")) ||
        !getenv("DBUS_SESSION_BUS_ADDRESS") || getenv("WAYLAND_DISPLAY") || getenv("DISPLAY")) {
        fprintf(stderr, "Run this client on a disposable test bus via tests/install.sh.\n");
        return 9;
    }
    int arabizi = 0, model = 0, failed = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--arabizi"))
            arabizi = 1;
        else if (!strcmp(argv[i], "--model"))
            model = 1;
        else
            return 3;
    }
    output = g_string_new("");
    FcitxGClient* c = fcitx_g_client_new();
    fcitx_g_client_set_display(c, "arabizi-check");
    fcitx_g_client_set_program(c, "arabizi-check");
    fcitx_g_client_set_use_batch_process_key_event(c, TRUE);
    g_signal_connect(c, "commit-string", G_CALLBACK(committed), NULL);
    g_signal_connect(c, "update-formatted-preedit", G_CALLBACK(preedit), NULL);
    g_signal_connect(c, "update-client-side-ui", G_CALLBACK(panel), NULL);
    for (int i = 0; i < 150 && !fcitx_g_client_is_valid(c); ++i)
        tick(20);
    if (!fcitx_g_client_is_valid(c))
        return 2;
    // Preedit and candidate rendering belong to this test client.
    fcitx_g_client_set_capability(c, (1ULL << 39) | (1ULL << 4) | (1ULL << 1));
    fcitx_g_client_focus_in(c);
    tick(60);
    if (arabizi) {
        // When the desktop is already in Arabizi, never toggle its mode.
        failed |= draft_test(c);
        numbers(c);
        if (model)
            failed |= model_test(c);
        type(c, "eb3atlo eb3atlha eb3atholo eb3atlo");
        key(c, XKB_KEY_Tab, 23, 0, FALSE);
        key(c, XKB_KEY_Tab, 23, 0, TRUE);
        type(c, " eb3atlo");
        for (int i = 0; i < 2; i++) {
            key(c, XKB_KEY_Tab, 23, 0, FALSE);
            key(c, XKB_KEY_Tab, 23, 0, TRUE);
        }
        type(c, " ");
    } else
        type(c, "abc ");
    if (!arabizi && strcmp(output->str, "abc ") == 0) {
        toggle(c);
        failed |= draft_test(c);
        numbers(c);
        if (model)
            failed |= model_test(c);
        type(c, "ezayak ya 7abibi? ana 3amel eh? 2026 ");
        type(c, "salam alikom, ana ayez aktob araby. ");
        type(c, "ana felbeit, welshoghl 3andy meeting bokra 12:30 ");
        type(c, "7elwaaaa bteshta8al eltatbee2 ");
        type(c, "eb3atlo eb3atlha eb3atholo ");
        type(c, "salam");
        key(c, XKB_KEY_Left, 113, 0, FALSE);
        key(c, XKB_KEY_Left, 113, 0, TRUE);
        type(c, " ");
        type(c, "3araby");
        toggle(c);
        type(c, " English");
    }
    fcitx_g_client_reset(c);
    fcitx_g_client_focus_out(c);
    tick(40);
    g_object_unref(c);
    puts(output->str);
    int status = strcmp(output->str,
                        arabizi ? "قوليلي حاجة سؤال قوليلي قولي قولولي شكرا غريب abc123 12:30 "
                                  "ابعتله ابعتلها ابعتهوله ابعتلو ابعتهوله "
                                : "abc قوليلي حاجة سؤال قوليلي قولي قولولي شكرا غريب abc123 12:30 "
                                  "إزيك يا حبيبي؟ أنا عامل إيه؟ 2026 سلام عليكم، أنا عايز أكتب "
                                  "عربي. أنا في البيت، والشغل عندي meeting بكرة 12:30 حلوة بتشتغل "
                                  "التطبيق ابعتله ابعتلها ابعتهوله salam عربي English") != 0;
    g_string_free(output, TRUE);
    return status || failed;
}
