"""A single disposable text entry for tests/toolkits.sh. Never reads other apps."""

import os
import sys
from pathlib import Path

kind = sys.argv[1]
title = "Arabizi-" + kind + "-test"
assert Path.cwd() == Path(os.environ["ARABIZI_LAB"])
assert Path.home() == Path.cwd() / "home"
fixture = Path(kind + ".txt")
fixture.write_text("")
if kind == "gtk":
    import gi

    gi.require_version("Gtk", "4.0")
    from gi.repository import GLib, Gtk

    Gtk.init()
    loop = GLib.MainLoop()
    win = Gtk.Window(title=title)
    box = Gtk.Entry()
    win.set_default_size(840, 65)
    win.set_child(box)
    box.connect("changed", lambda entry: fixture.write_text(entry.get_text()))
    win.present()
    box.grab_focus()
    GLib.timeout_add_seconds(20, loop.quit)
    loop.run()
elif kind == "qt":
    from PySide6.QtCore import QTimer
    from PySide6.QtWidgets import QApplication, QLineEdit

    app = QApplication([])
    box = QLineEdit()
    box.setWindowTitle(title)
    box.resize(840, 65)
    box.textChanged.connect(lambda text: fixture.write_text(text))
    box.show()
    box.setFocus()
    QTimer.singleShot(20000, app.quit)
    app.exec()
else:
    sys.exit(2)
