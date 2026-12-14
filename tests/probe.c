#include <fcitx-gclient/fcitxgclient.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xkbcommon/xkbcommon-keysyms.h>
static GString* output;
static void committed(FcitxGClient* client, const char* text, gpointer data) {
    g_string_append(output, text);
}
static void tick(int ms) {
    gint64 end = g_get_monotonic_time() + ms * 1000;
    do {
        while (g_main_context_iteration(NULL, FALSE)) {
        }
        if (ms > 0)
            g_usleep(500);
    } while (g_get_monotonic_time() < end);
}
static int key(FcitxGClient* c, unsigned sym, unsigned code, unsigned mod, gboolean release) {
    return fcitx_g_client_process_key_sync(c, sym, code, mod, release,
                                           (guint32)(g_get_monotonic_time() / 1000));
}
static void press(FcitxGClient* c, unsigned sym, unsigned code, unsigned mod) {
    key(c, sym, code, mod, FALSE);
    key(c, sym, code, mod, TRUE);
}
static void compose(FcitxGClient* c, const char* s) {
    for (; *s; s++) {
        if (!key(c, *s, 0, 0, FALSE))
            g_string_append_c(output, *s);
        key(c, *s, 0, 0, TRUE);
    }
}
static void expect(const char* test, const char* s) {
    tick(4);
    if (strcmp(output->str, s)) {
        fprintf(stderr, "%s gave [%s], expected [%s]\n", test, output->str, s);
        exit(4);
    }
    g_string_truncate(output, 0);
}
static void number_tests(FcitxGClient* c) {
    g_string_truncate(output, 0);
    for (int mod = 0; mod <= 16; mod += 16) {
        press(c, XKB_KEY_KP_2, 88, mod);
        compose(c, "oleely ");
        compose(c, "eb");
        press(c, XKB_KEY_KP_3, 89, mod);
        compose(c, "atlo ");
        compose(c, "sa");
        press(c, XKB_KEY_KP_7, 79, mod);
        compose(c, " ");
        expect("keypad at start, middle and end", "قوليلي ابعتله صح ");
        press(c, XKB_KEY_KP_1, 87, mod);
        press(c, XKB_KEY_KP_2, 88, mod);
        press(c, XKB_KEY_KP_Decimal, 91, mod);
        press(c, XKB_KEY_KP_5, 84, mod);
        press(c, XKB_KEY_KP_0, 90, mod);
        press(c, XKB_KEY_KP_Add, 86, mod);
        press(c, XKB_KEY_KP_3, 89, mod);
        press(c, XKB_KEY_KP_Enter, 104, mod);
        expect("keypad decimal and arithmetic", "12.50+3");
    }
    compose(c, "abc123 v1 USB3 12:30 ");
    expect("preserve identifiers and numbers", "abc123 v1 USB3 12:30 ");
    compose(c, "2oleely");
    press(c, XKB_KEY_space, 65, 1);
    expect("raw spelling", "2oleely ");
    compose(c, "zzmissing");
    press(c, XKB_KEY_F2, 68, 0);
    compose(c, "ab");
    press(c, XKB_KEY_KP_3, 89, 16);
    compose(c, "tlh");
    press(c, XKB_KEY_Return, 36, 1);
    expect("keypad in teaching editor", "ابعتله");
    fprintf(stderr, "Number row, numeric keypad and raw spelling passed.\n");
}
static void editor_tests(FcitxGClient* c) {
    char* path =
        g_build_filename(getenv("HOME"), ".config", "fcitx5", "arabizi", "personal.tsv", NULL);
    g_string_truncate(output, 0);
    compose(c, "eb3atlo");
    press(c, XKB_KEY_F2, 68, 0);
    compose(c, "syf");
    press(c, XKB_KEY_Escape, 9, 0);
    press(c, XKB_KEY_Return, 36, 0);
    expect("cancel", "ابعتله");
    compose(c, "zizoosh");
    press(c, XKB_KEY_F2, 68, 0);
    compose(c, "zyzwsh");
    press(c, XKB_KEY_Return, 36, 1);
    expect("insert once", "زيزوش");
    compose(c, "zzmissing");
    press(c, XKB_KEY_F2, 68, 0);
    compose(c, "ab3tlh");
    press(c, XKB_KEY_Return, 36, 1);
    expect("spell the user's word from scratch", "ابعتله");
    g_assert_false(g_file_test(path, G_FILE_TEST_EXISTS));
    compose(c, "zizoosh");
    press(c, XKB_KEY_F2, 68, 0);
    compose(c, "zyzwsh");
    press(c, XKB_KEY_Return, 36, 0);
    expect("save unknown name", "زيزوش");
    g_assert_true(g_file_test(path, G_FILE_TEST_IS_REGULAR));
    compose(c, "ZIZOOSH ");
    expect("repeat saved spelling", "زيزوش ");
    compose(c, "eb3atlo");
    press(c, XKB_KEY_Tab, 23, 0);
    press(c, XKB_KEY_F2, 68, 0);
    press(c, XKB_KEY_Return, 36, 0);
    compose(c, " eb3atlo ");
    expect("promote alternate", "ابعتلو ابعتلو ");
    compose(c, "eb3atlo");
    press(c, XKB_KEY_F2, 68, 0);
    press(c, XKB_KEY_Delete, 119, 4);
    press(c, XKB_KEY_Return, 36, 0);
    expect("reset suggestion", "ابعتله");
    g_free(path);
    fprintf(stderr, "Editor tests passed.\n");
}
int main(void) {
    const char* lab = getenv("ARABIZI_LAB");
    if (!lab || !*lab || g_strcmp0(lab, getenv("XDG_RUNTIME_DIR")) || getenv("DISPLAY") ||
        getenv("WAYLAND_DISPLAY"))
        return 9;
    g_autofree char* home = g_build_filename(lab, "home", NULL);
    if (g_strcmp0(home, getenv("HOME")))
        return 9;
    output = g_string_new("");
    FcitxGClient* c = fcitx_g_client_new();
    fcitx_g_client_set_display(c, "arabizi-eval");
    fcitx_g_client_set_program(c, "arabizi-eval");
    fcitx_g_client_set_use_batch_process_key_event(c, TRUE);
    g_signal_connect(c, "commit-string", G_CALLBACK(committed), NULL);
    for (int i = 0; i < 150 && !fcitx_g_client_is_valid(c); ++i)
        tick(20);
    if (!fcitx_g_client_is_valid(c))
        return 2;
    fcitx_g_client_set_capability(c, (1ULL << 39) | (1ULL << 1));
    fcitx_g_client_focus_in(c);
    tick(60);
    gint64 t = g_get_monotonic_time();
    key(c, XKB_KEY_Alt_L, 64, 0, FALSE);
    key(c, XKB_KEY_Shift_L, 50, 8, FALSE);
    key(c, XKB_KEY_Shift_L, 50, 9, TRUE);
    key(c, XKB_KEY_Alt_L, 64, 8, TRUE);
    key(c, 's', 0, 0, FALSE);
    key(c, XKB_KEY_Escape, 0, 0, FALSE);
    fprintf(stderr, "cold start through first input %.1f ms\n",
            (g_get_monotonic_time() - t) / 1000.);
    tick(275);
    char line[8192];
    int64_t n = 0;
    t = g_get_monotonic_time();
    gboolean compare = getenv("ARABIZI_COMPARE") != NULL;
    while (fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\t\n")] = 0;
        printf("%s", line);
        for (int mode = 0; mode < (compare ? 3 : 1); ++mode) {
            fcitx_g_client_reset(c);
            g_string_truncate(output, 0);
            for (const char* p = line; *p; ++p) {
                unsigned sym = *p, code = 0, mod = (mode == 1) ? 16 : 0;
                if (*p >= '0' && *p <= '9') {
                    static const unsigned keypad_codes[] = {90, 87, 88, 89, 83, 84, 85, 79, 80, 81};
                    if (mode == 0)
                        code = *p == '0' ? 19 : (*p - '1' + 10);
                    else {
                        sym = XKB_KEY_KP_0 + (*p - '0');
                        code = keypad_codes[*p - '0'];
                    }
                }
                if (!key(c, sym, code, mod, FALSE))
                    g_string_append_c(output, *p);
                key(c, sym, code, mod, TRUE);
                n++;
            }
            press(c, XKB_KEY_Return, 36, 0);
            tick(0);
            printf("\t%s", output->str);
        }
        printf("\n");
    }
    fprintf(stderr, "%ld keys %.1f ms\n", n, (g_get_monotonic_time() - t) / 1000.);
    fcitx_g_client_reset(c);
    if (!compare) {
        number_tests(c);
        editor_tests(c);
    }
    fcitx_g_client_focus_out(c);
    tick(20);
    g_object_unref(c);
    g_string_free(output, TRUE);
}
