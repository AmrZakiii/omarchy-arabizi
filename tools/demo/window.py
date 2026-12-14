#!/usr/bin/env python3
"""A real GTK text field for the private demo. Fcitx draws the popup."""

import os
from pathlib import Path

import gi

gi.require_version("Gtk", "4.0")
from gi.repository import Gdk, GLib, Gtk  # noqa: E402

lab = Path(os.environ["ARABIZI_LAB"])
if lab != Path.cwd() or lab / "home" != Path.home() or lab != Path(os.environ["XDG_RUNTIME_DIR"]):
    raise SystemExit("Start this window from tools/demo.sh only.")

Gtk.init()
settings = Gtk.Settings.get_default()
settings.set_property("gtk-cursor-blink", False)
settings.set_property("gtk-enable-animations", False)
provider = Gtk.CssProvider()
provider.load_from_path("demo/style.css")
Gtk.StyleContext.add_provider_for_display(
    Gdk.Display.get_default(), provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
)
loop = GLib.MainLoop()
window = Gtk.Window(title="Arabizi-Demo")
window.set_default_size(960, 540)
window.set_decorated(False)
surface = Gtk.Fixed()
window.set_child(surface)


def label(text, css, x, y):
    item = Gtk.Label(label=text)
    item.add_css_class(css)
    surface.put(item, x, y)
    return item


def picture(file, x, y, w, h):
    item = Gtk.Picture.new_for_filename(file)
    item.set_size_request(w, h)
    surface.put(item, x, y)


picture("icon.svg", 56, 42, 48, 48)
brand = label("Omarchy Arabizi", "brand", 118, 47)
picture("demo/river.svg", 727, 14, 184, 90)
title = label("", "title", 53, 125)
title.set_markup('Type in Latin. <span foreground="#144ad6">Write in Arabic.</span>')
box = Gtk.Entry()
box.set_size_request(848, 98)
box.set_placeholder_text("Try 2oleely")
box.set_alignment(0)
surface.put(box, 56, 216)
committed = lab / "committed.txt"
committed.write_text("")
box.connect("changed", lambda entry: committed.write_text(entry.get_text()))
rule = Gtk.Box()
rule.set_size_request(848, 2)
rule.add_css_class("rule")
surface.put(rule, 56, 412)
state = label("", "key", 56, 448)
state.set_size_request(112, 50)
hint = label("", "hint", 188, 456)
label("EGYPTIAN ARABIC", "tag", 732, 465)
last = ""


def guide():
    # The recording script supplies captions. No keys are intercepted by the UI.
    global last
    message = Path("guide").read_text().strip()
    if message != last and "|" in message:
        last = message
        key, description = message.split("|", 1)
        state.set_label(key)
        hint.set_label(description)
        if key in ("Space", "Tab", "←", "Enter"):
            state.add_css_class("action")
        else:
            state.remove_css_class("action")
    return True


guide()
GLib.timeout_add(16, guide)
window.present()
box.grab_focus()
GLib.timeout_add_seconds(90, loop.quit)
loop.run()
