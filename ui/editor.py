#!/usr/bin/python3
"""Transient, non-focusing letter palette for Egyptian Arabizi. The input method owns the draft."""

import ctypes
import os
import re
import socket
import sys
import tomllib
from pathlib import Path

# Only the input method can supply this window's private, connected socket.
try:
    link = socket.socket(fileno=0)
    if link.family != socket.AF_UNIX or link.type != socket.SOCK_SEQPACKET:
        sys.exit(1)
except OSError:
    sys.exit(1)
os.environ.update(GDK_BACKEND="wayland", GTK_A11Y="none", GSK_RENDERER="cairo")
ctypes.CDLL("libgtk4-layer-shell.so.0", mode=ctypes.RTLD_GLOBAL)
import gi  # noqa: E402

gi.require_version("Gtk", "4.0")
gi.require_version("Gtk4LayerShell", "1.0")
from gi.repository import Gdk, GLib, Gtk, Pango  # noqa: E402
from gi.repository import Gtk4LayerShell as Layer  # noqa: E402

Gtk.init()
if not Gdk.Display.get_default() or not Layer.is_supported():
    sys.exit(1)
loop = GLib.MainLoop()


def send(action):
    try:
        link.send(action.encode(), socket.MSG_DONTWAIT | socket.MSG_NOSIGNAL)
    except OSError:
        loop.quit()


def colors():
    fallback = {
        "background": "#eff1f5",
        "foreground": "#4c4f69",
        "selection": "#ccd0da",
        "accent": "#1e66f5",
        "red": "#d20f39",
    }
    try:
        path = Path.home() / ".local/state/omarchy/current/theme/colors.toml"
        theme = tomllib.loads(path.read_text())
    except (OSError, ValueError):
        theme = {}
    return {
        k: theme[k] if re.fullmatch("#[a-fA-F0-9]{6}", str(theme.get(k, ""))) else v
        for k, v in fallback.items()
    }


def blend(a, b, amount):
    rgb = (
        round((1 - amount) * int(a[i : i + 2], 16) + amount * int(b[i : i + 2], 16))
        for i in (1, 3, 5)
    )
    return "#%02x%02x%02x" % tuple(rgb)


def lightness(color):
    values = [int(color[i : i + 2], 16) / 255 for i in (1, 3, 5)]
    return sum(
        w * (v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4)
        for v, w in zip(values, (0.2126, 0.7152, 0.0722))
    )


def readable(color, surface, target=4.6):
    # Keep the local accent where possible, even on low-contrast custom themes.
    ink = "#10121e" if lightness(surface) > 0.18 else "#ffffff"
    for step in range(21):
        tone = blend(color, ink, step / 20)
        lo, hi = sorted((lightness(tone), lightness(surface)))
        if (hi + 0.05) / (lo + 0.05) >= target:
            return tone
    return ink


def style():
    c = colors()
    bg, fg, accent = c["background"], c["foreground"], c["accent"]
    light = lightness(bg) > lightness(fg)
    c["card"] = blend(bg, "#ffffff", 0.80 if light else 0.038)
    c["cap"] = blend(bg, "#ffffff", 1 if light else 0.093)
    c["ink"] = readable(blend(fg, "#121527" if light else "#ffffff", 0.36), c["card"])
    c["muted"] = readable(blend(c["card"], c["ink"], 0.73), c["card"])
    c["brand"] = readable(accent, c["card"])
    c["pill"] = blend(c["card"], accent, 0.105 if light else 0.15)
    c["link"] = readable(accent, c["pill"])
    c["warning"] = readable(c["red"], c["card"])
    c["primary"] = blend(accent, "#000000" if light else "#ffffff", 0.20 if light else 0.11)
    c["on"] = readable("#ffffff" if light else bg, c["primary"])
    c["legend"] = readable(blend(c["cap"], c["ink"], 0.70), c["cap"])
    provider = Gtk.CssProvider()
    provider.load_from_string(
        """
    @define-color card %(card)s;
    @define-color ink %(ink)s;
    @define-color key %(cap)s;
    @define-color muted %(muted)s;
    @define-color primary %(primary)s;
    @define-color action %(on)s;
    @define-color brand %(brand)s;
    @define-color link %(link)s;
    @define-color tint %(pill)s;
    @define-color warning %(warning)s;
    @define-color line mix(@card,@ink,0.15);
    @define-color well mix(@card,@ink,0.05);
    window { background:transparent; }
    .sheet { background:@card; color:@ink; border:1px solid mix(@card,@ink,0.19);
        border-radius:21px; padding:16px 18px 18px; margin:14px 22px 24px;
        box-shadow:0 6px 18px alpha(black,0.14), 0 2px 5px alpha(black,0.06);
        font:14px "Adwaita Sans","Noto Sans",sans-serif; }
    label, image { color:inherit; }
    .mark { background:@primary; color:@action; border-radius:11px; min-width:35px;
        min-height:35px; font:700 22px "Noto Sans Arabic UI",sans-serif; padding-bottom:1px; }
    .title { font-size:18px; font-weight:700; letter-spacing:-0.35px; }
    .latin { font:600 14px "JetBrains Mono",monospace; color:@link;
        background:@tint; padding:3px 9px; border-radius:7px; }
    .muted { font-size:13px; color:@muted; }
    .error { color:@warning; }
    .badge { font-size:12px; font-weight:600; color:@muted; background:@well;
        border:1px solid @line; border-radius:5px; padding:1px 5px; }
    .field { min-height:55px; border:1px solid alpha(@brand,.50); border-radius:13px;
        padding:0 10px; background:@key; box-shadow:0 0 0 3px alpha(@brand,.065); }
    .word { font: 600 26px "Noto Sans Arabic UI",sans-serif; padding:1px 6px; border-radius:6px; }
    .word.literal { font:500 20px "JetBrains Mono",monospace; }
    .word.empty { font:400 15px "Adwaita Sans",sans-serif; color:@muted; }
    .selected { background:mix(@key,@primary,.21); }
    button { min-width:0; min-height:0; background:@well; color:@ink; padding:7px 10px;
        border-radius:9px; border:1px solid transparent; font:600 14px "Adwaita Sans","Noto Sans",sans-serif;
        box-shadow:none; text-shadow:none; outline:none; transition:background 100ms ease; }
    button.flat, button.close, button.forget { background:transparent; color:@muted; padding:5px 7px; }
    button.paste { background:@tint; color:@link; padding:6px 10px; }
    button.close { background:@well; }
    button.key { padding:0; min-height:43px; background:@key;
        border:1px solid @line; box-shadow:0 1px 0 alpha(@ink,.12); }
    .glyph { font: 500 23px "Noto Sans Arabic UI",sans-serif; margin:4px 0 0 6px; }
    .shortcut { color:%(legend)s; font:500 12px "JetBrains Mono",monospace; margin:2px 0 0 5px; }
    .shortcut.digit { color:@brand; font-weight:700; }
    button.guess { font:500 17px "Noto Sans Arabic UI",sans-serif; padding:1px 7px; min-height:33px; }
    button.guess.literal { font:500 14px "JetBrains Mono",monospace; }
    button.guess.active { background:@tint; border-color:alpha(@brand,.55); color:@link; }
    button.tool { padding:6px 10px; min-height:22px; }
    button.once { padding:9px 12px; background:transparent; border-color:@line; }
    button:hover { background:mix(@card,@primary,0.15); border-color:alpha(@brand,.45); }
    button.forget:hover { background:alpha(@warning,.08); color:@warning; border-color:transparent; }
    button:active { background:mix(@card,@primary,0.26); box-shadow:none; }
    button.primary { background:@primary; color:@action; font-weight:700; padding:9px 14px; }
    button.primary:hover { background:mix(@primary,@ink,0.10); }
    button.primary:active { background:mix(@primary,@ink,0.18); }
    button:disabled, button:disabled:hover { opacity:.5; }
    .divider { background:@line; min-height:1px; }
    .small .key { min-height:35px; }
    .small .glyph { font-size:20px; }
    .small .shortcut { font-size:10px; margin:1px 0 0 3px; }
    .small .field { min-height:47px; }
    .small .guess { min-height:29px; }
    .small .tool { padding:4px 7px; }
    .small .title { font-size:16px; }
    .small.sheet { padding:11px 13px 12px; margin:8px 14px 14px; }
    """
        % c
    )
    Gtk.StyleContext.add_provider_for_display(Gdk.Display.get_default(), provider, 800)


def row(spacing=6):
    return Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=spacing)


def label(text, css=""):
    widget = Gtk.Label(label=text)
    for name in css.split():
        widget.add_css_class(name)
    return widget


def stretch():
    return Gtk.Box(hexpand=True)


def icon(name, size=16):
    """Small line icons that use the button's foreground in every palette."""
    strokes = {
        "left": ((14, 8, 2, 8), (7, 3, 2, 8, 7, 13)),
        "right": ((2, 8, 14, 8), (9, 3, 14, 8, 9, 13)),
        "close": ((3.5, 3.5, 12.5, 12.5), (3.5, 12.5, 12.5, 3.5)),
        "back": (
            (5.5, 3, 14.5, 3, 14.5, 13, 5.5, 13, 1, 8, 5.5, 3),
            (8, 6, 11.5, 10),
            (8, 10, 11.5, 6),
        ),
        "enter": ((14, 3.5, 14, 9.5, 2, 9.5), (5.5, 6, 2, 9.5, 5.5, 13)),
        "paste": (
            (5, 3, 3, 3, 3, 14.5, 13, 14.5, 13, 3, 11, 3),
            (5.5, 1.5, 10.5, 1.5, 10.5, 4.5, 5.5, 4.5, 5.5, 1.5),
            (6, 8, 10, 8),
            (6, 11, 9, 11),
        ),
        "forget": (
            (2, 4, 14, 4),
            (6, 4, 6, 1.5, 10, 1.5, 10, 4),
            (3.5, 4, 4.5, 14, 11.5, 14, 12.5, 4),
            (6.5, 7, 6.8, 11.5),
            (9.5, 7, 9.2, 11.5),
        ),
    }

    def draw(area, context, width, height):
        color = area.get_color()
        context.set_source_rgba(color.red, color.green, color.blue, color.alpha)
        context.translate((width - size) / 2, (height - size) / 2)
        context.scale(size / 16, size / 16)
        context.set_line_width(1.5)
        context.set_line_join(1)
        context.set_line_cap(1)
        for line in strokes[name]:
            context.move_to(*line[:2])
            for i in range(2, len(line), 2):
                context.line_to(line[i], line[i + 1])
            context.stroke()

    area = Gtk.DrawingArea(content_width=size, content_height=size, can_target=False)
    area.set_draw_func(draw)
    return area


def button(text, command, css="", symbol=None, tip=None):
    b = Gtk.Button(focusable=False, valign=Gtk.Align.CENTER)
    b.set_cursor_from_name("pointer")
    for name in css.split():
        b.add_css_class(name)
    if symbol:
        contents = row(7)
        if symbol != "enter":
            contents.append(icon(symbol))
        if text:
            contents.append(label(text))
        if symbol == "enter":
            contents.append(icon(symbol))
        b.set_child(contents)
    elif text:
        b.set_child(label(text))
    if tip:
        b.set_tooltip_text(tip)
    b.connect("clicked", lambda *_: send(command))
    return b


class Panel:
    def __init__(self, source, alphabet, guesses):
        win = self.win = Gtk.Window(title="Arabizi spelling")
        win.set_decorated(False)
        win.set_resizable(False)
        Layer.init_for_window(win)
        Layer.set_namespace(win, "omarchy-arabizi")
        Layer.set_layer(win, Layer.Layer.OVERLAY)
        Layer.set_keyboard_mode(win, Layer.KeyboardMode.NONE)
        Layer.set_anchor(win, Layer.Edge.BOTTOM, True)
        Layer.set_exclusive_zone(win, 0)
        monitors = [m.get_geometry() for m in Gdk.Display.get_default().get_monitors()]
        small = any(m.width < 670 or m.height < 650 for m in monitors)
        narrow = any(m.width < 550 for m in monitors)
        Layer.set_margin(win, Layer.Edge.BOTTOM, 4 if small else 10)
        body = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8 if small else 12)
        body.add_css_class("sheet")
        if small:
            body.add_css_class("small")
        body.set_size_request(min([620] + [m.width - 20 for m in monitors]), -1)
        win.set_child(body)

        header = row(8 if small else 10)
        header.append(label("ع", "mark"))
        if not narrow:
            header.append(label("Edit spelling", "title"))
        latin = label(source, "latin")
        latin.set_valign(Gtk.Align.CENTER)
        latin.set_max_width_chars(13 if small else 19)
        latin.set_ellipsize(Pango.EllipsizeMode.MIDDLE)
        latin.set_tooltip_text(source)
        header.append(latin)
        header.append(stretch())
        self.forget = button(
            "" if narrow else "Forget",
            "forget",
            "forget",
            "forget",
            "Remove this saved spelling  ·  Ctrl+Delete",
        )
        header.append(self.forget)
        header.append(
            button(
                "Esc" if not narrow else "",
                "cancel",
                "close",
                "close",
                "Return to suggestions without saving  ·  Esc",
            )
        )
        body.append(header)

        field = row(4)
        field.add_css_class("field")
        field.append(button("Paste", "paste", "paste", "paste", "Paste an Arabic word  ·  Ctrl+V"))
        self.clear = button("Clear", "clear", "flat", tip="Clear the draft")
        field.append(self.clear)
        field.append(stretch())
        self.word = label("", "word")
        self.word.set_ellipsize(Pango.EllipsizeMode.START)
        self.word.set_max_width_chars(18)
        self.word.set_xalign(1.0)
        self.word.set_valign(Gtk.Align.CENTER)
        gesture = Gtk.GestureClick.new()
        gesture.connect("pressed", self.place_cursor)
        self.word.add_controller(gesture)
        self.word.set_cursor_from_name("text")
        # Draw a real cursor without inserting a glyph that breaks Arabic shaping.
        overlay = Gtk.Overlay(valign=Gtk.Align.CENTER)
        overlay.set_child(self.word)
        self.marker = Gtk.DrawingArea(can_target=False)
        self.marker.set_draw_func(self.draw_cursor)
        overlay.add_overlay(self.marker)
        field.append(overlay)
        body.append(field)

        self.guesses = guesses
        self.picks = []
        options = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        cols = len(guesses) if len(guesses) <= 5 else (len(guesses) + 1) // 2
        if narrow:
            cols = min(cols, 3)
        for i, word in enumerate(guesses):
            if i % cols == 0:
                choices = row(6)
                choices.set_homogeneous(True)
                options.append(choices)
            css = "guess literal" if word == source else "guess"
            b = button(word, "pick " + str(i), css, tip=word)
            b.get_child().set_ellipsize(Pango.EllipsizeMode.MIDDLE)
            b.get_child().set_max_width_chars(8)
            b.set_hexpand(True)
            choices.append(b)
            self.picks.append(b)
        body.append(options)

        tips = row(6)
        self.hint = label("", "muted")
        self.hint.set_xalign(0)
        self.hint.set_hexpand(True)
        self.hint.set_ellipsize(Pango.EllipsizeMode.END)
        tips.append(self.hint)
        if not narrow and len(guesses) > 1:
            tips.append(label("Tab", "badge"))
            tips.append(label("Next suggestion", "muted"))
        body.append(tips)

        keys = Gtk.Grid(
            column_spacing=5 if small else 6,
            row_spacing=6,
            column_homogeneous=True,
            row_homogeneous=True,
        )
        for i, item in enumerate(alphabet.split()):
            letter, key = item[0], item[1:]
            cap = Gtk.Overlay()
            cap.set_child(label(letter, "glyph"))
            shortcut = label(key, "shortcut digit" if key.isdigit() else "shortcut")
            shortcut.set_halign(Gtk.Align.START)
            shortcut.set_valign(Gtk.Align.START)
            cap.add_overlay(shortcut)
            b = button("", "add " + letter, "key", tip=letter + "   ·   " + key)
            b.set_child(cap)
            keys.attach(b, 8 - i % 9, i // 9, 1, 1)
        body.append(keys)

        body.append(Gtk.Separator(orientation=Gtk.Orientation.HORIZONTAL, css_classes=["divider"]))
        controls = row(6)
        controls.append(button("", "left", "tool", "left", "Move left"))
        controls.append(button("", "right", "tool", "right", "Move right"))
        controls.append(button("Space", "space", "tool"))
        controls.append(button("", "back", "tool", "back", "Backspace"))
        controls.append(stretch())
        if narrow:
            body.append(controls)
            controls = row(6)
            controls.append(stretch())
        self.once = button(
            "Insert once", "once", "once", tip="Insert without saving  ·  Shift+Enter"
        )
        self.save = button(
            "Save & insert",
            "save",
            "primary",
            "enter",
            "Remember this spelling and insert it  ·  Enter",
        )
        controls.append(self.once)
        controls.append(self.save)
        body.append(controls)
        win.connect("close-request", self.close)
        win.present()

    def close(self, *_):
        send("cancel")
        loop.quit()
        return True

    def update(self, text, pos, replace, saved, message):
        self.content, self.caret, self.replace = text, pos, replace
        self.forget.set_visible(saved)
        self.word.set_text(text or "Type a spelling")
        self.word.set_tooltip_text(text or None)
        self.marker.queue_draw()
        self.save.set_sensitive(bool(text.strip()))
        self.once.set_sensitive(bool(text.strip()))
        self.clear.set_sensitive(bool(text))
        for name, active in [
            ("selected", replace and text),
            ("empty", not text),
            ("literal", text and text.isascii()),
        ]:
            if active:
                self.word.add_css_class(name)
            else:
                self.word.remove_css_class(name)
        for b, guess in zip(self.picks, self.guesses):
            if guess == text:
                b.add_css_class("active")
            else:
                b.remove_css_class("active")
        hint = (
            "Type or tap a letter to replace the selection."
            if replace and text
            else "Hold Shift for capital letters. Use ← → to move."
        )
        self.hint.set_text(message or hint)
        self.hint.set_tooltip_text(message or hint)
        if message:
            self.hint.add_css_class("error")
        else:
            self.hint.remove_css_class("error")

    def draw_cursor(self, area, context, width, height):
        if getattr(self, "replace", True) or not self.content:
            return
        layout = self.word.get_layout()
        x0, y0 = self.word.get_layout_offsets()
        strong, _ = layout.get_cursor_pos(len(self.content[: self.caret].encode()))
        x = round(x0 + strong.x / Pango.SCALE)
        color = self.word.get_color()
        context.set_source_rgba(color.red, color.green, color.blue, 0.92)
        context.rectangle(max(0, min(width - 2, x)), 4, 2, height - 8)
        context.fill()

    def place_cursor(self, gesture, count, x, y):
        if not self.content or self.content.isascii():
            return
        layout = self.word.get_layout()
        x0, y0 = self.word.get_layout_offsets()
        inside, index, trailing = layout.xy_to_index(
            int((x - x0) * Pango.SCALE), int((y - y0) * Pango.SCALE)
        )
        n = len(layout.get_text().encode()[:index].decode("utf-8", errors="ignore")) + trailing
        send("cursor " + str(max(0, min(len(self.content), n))))


panel = None


def receive(*_):
    global panel
    try:
        packet = link.recv(8192)
        if packet:
            source, text, pos, replace, saved, message, alphabet, *guesses = packet.decode().split(
                "\t"
            )
            if panel is None:
                panel = Panel(source, alphabet, guesses)
            panel.update(text, int(pos), replace == "1", saved == "1", message)
            return True
    except (OSError, ValueError):
        pass
    loop.quit()
    return False


style()
GLib.io_add_watch(
    link.fileno(), GLib.PRIORITY_DEFAULT, GLib.IO_IN | GLib.IO_HUP | GLib.IO_ERR, receive
)
try:
    link.send(b"ready")
except OSError:
    sys.exit(0)
loop.run()
link.close()
