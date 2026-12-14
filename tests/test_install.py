#!/usr/bin/env python3
"""Installer checks confined to synthetic files, with no daemon or desktop."""

import json
import os
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import setup as installer


class InstallationTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="arabizi-install-")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.home = self.root / "new user"
        self.home.mkdir()
        self.stage = self.root / "stage"
        self.enterContext(patch.dict(os.environ, {"HOME": str(self.home)}, clear=True))
        self.enterContext(patch.object(installer, "STAGE", self.stage))
        self.enterContext(redirect_stdout(StringIO()))
        self.app = installer.Install()
        self.stage_files(installer.BASE)

    def stage_files(self, names):
        for name in names:
            path = self.stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("[Addon]\nLibrary=arabizi\n" if name == installer.ADDON else "content")

    def change(self, action="install"):
        with self.app.lock():
            self.app.change(action)

    def test_preview_is_read_only(self):
        self.app.change("plan")
        self.assertEqual(list(self.home.iterdir()), [])

    def test_uninstall_preserves_spelling_profile_and_unrelated_files(self):
        keep = [
            self.home / ".config/fcitx5" / name
            for name in ("config", "profile", "arabizi/personal.tsv")
        ]
        keep.append(self.home / ".local/share/fcitx5/arabizi/user_dictionary.tsv")
        for path in keep:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("untouched")
        self.change()
        self.change()
        self.app.check()
        self.assertIn(
            "Library=" + str(self.app.destination(installer.LIB).with_suffix("")),
            self.app.destination(installer.ADDON).read_text(),
        )
        self.change("uninstall")
        self.change("uninstall")
        self.assertEqual([p.read_text() for p in keep], ["untouched"] * len(keep))
        self.assertFalse(self.app.manifest.exists())
        self.assertFalse(any(self.app.destination(n).exists() for n in installer.BASE))

    def test_refuse_unowned_or_modified_files(self):
        target = self.app.destination(installer.ADDON)
        target.parent.mkdir(parents=True)
        target.write_text("already here")
        with self.assertRaises(installer.SetupError):
            self.change()
        self.assertEqual(target.read_text(), "already here")
        self.assertFalse(self.app.destination(installer.LIB).exists())
        target.unlink()
        self.change()
        target.write_text("hand edited")
        for operation in ("uninstall", "install"):
            with self.assertRaises(installer.SetupError):
                self.change(operation)
        self.assertEqual(target.read_text(), "hand edited")
        self.assertTrue(self.app.destination(installer.LIB).exists())

    def test_symlinks_are_not_followed(self):
        lib = self.app.destination(installer.LIB)
        lib.parent.mkdir(parents=True)
        lib.symlink_to(self.root / "other")
        with self.assertRaises(installer.SetupError):
            self.change()
        lib.unlink()
        lib.parent.rmdir()
        lib.parent.symlink_to(self.root)
        with self.assertRaises(installer.SetupError):
            self.change()
        self.assertFalse((self.root / lib.name).exists())

    def test_rollback_after_partial_upgrade(self):
        self.change()
        lib = self.app.destination(installer.LIB)
        (self.stage / installer.LIB).write_text("next version")
        actual = installer.write_atomic

        def fail_once(target, content, mode):
            if content == self.stage / installer.METHOD:
                self.assertEqual(lib.read_text(), "next version")
                raise OSError("simulated failure")
            actual(target, content, mode)

        with patch.object(installer, "write_atomic", side_effect=fail_once):
            with self.assertRaises(OSError):
                self.change()
        self.assertEqual(lib.read_text(), "content")
        self.app.check()

    def test_missing_files_can_be_restored(self):
        self.change()
        self.app.destination(installer.LIB).unlink()
        with self.assertRaises(installer.SetupError):
            self.app.check()
        self.change()
        self.app.check()

    def test_manifest_cannot_target_other_files(self):
        self.change()
        record = json.loads(self.app.manifest.read_text())
        other = self.home / "another"
        other.write_text("keep")
        record["files"][str(other)] = installer.sha(other)
        self.app.manifest.write_text(json.dumps(record))
        with self.assertRaises(installer.SetupError):
            self.change("uninstall")
        self.assertEqual(other.read_text(), "keep")

    def test_custom_roots_and_profile_switch(self):
        os.environ["XDG_DATA_HOME"] = str(self.home / "data")
        os.environ["XDG_STATE_HOME"] = str(self.home / "state")
        self.app = installer.Install()
        self.stage_files(installer.SMART)
        self.change()
        worker = self.app.destination(installer.MODEL + "arabizi-ctc")
        self.assertTrue(worker.is_relative_to(self.home / "data"))
        self.assertTrue(os.access(worker, os.X_OK))
        self.assertTrue(self.app.manifest.is_relative_to(self.home / "state"))
        for name in installer.SMART:
            (self.stage / name).unlink()
        (self.stage / installer.MODEL).rmdir()
        self.change()
        self.assertFalse(worker.exists())
        self.app.check()
        self.change("uninstall")


if __name__ == "__main__":
    unittest.main()
