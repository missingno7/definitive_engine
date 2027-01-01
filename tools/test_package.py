import hashlib
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from package import check_release_data, inspect_entry, replace_latest


class DesktopPackageTest(unittest.TestCase):
    def test_original_names_are_reserved_in_every_package(self):
        cfg = {"import": {"files": [["ARCHIVE", [4, hashlib.sha256(b"data").hexdigest()]]]},
               "desktop": {"original_names": ["ORIGINAL.EXE"]}}
        with TemporaryDirectory() as folder:
            payload = Path(folder) / "player"
            payload.write_bytes(b"clean")
            for name in ("Original.exe", "assets/game/oRIGINAL.ExE"):
                with self.assertRaisesRegex(ValueError, "Game data in package"):
                    inspect_entry(name, payload, cfg)
            inspect_entry("original_definitive.exe", payload, cfg)
            payload.write_bytes(b"data")
            with self.assertRaisesRegex(ValueError, "Renamed game data"):
                inspect_entry("file.bin", payload, cfg)

    def test_original_data_in_the_source_stops_a_release(self):
        with self.assertRaisesRegex(ValueError, "still embeds original game data"):
            check_release_data({"bundled_original": ["texts.c"]})
        check_release_data({"bundled_original": ["texts.c"], "private": True})
        check_release_data({})

    def test_failed_swap_preserves_previous_files(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            latest = root / "latest"
            latest.mkdir()
            (latest / "old").touch()
            with self.assertRaises(OSError):
                replace_latest(root / "absent", latest, root / "previous")
            self.assertTrue((latest / "old").is_file())
            player = root / "staged"
            player.mkdir()
            (player / "new").touch()
            replace_latest(player, latest, root / "previous")
            self.assertEqual(list(latest.iterdir()), [latest / "new"])


if __name__ == "__main__":
    unittest.main()
