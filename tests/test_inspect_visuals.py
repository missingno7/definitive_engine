import csv
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from inspect_visuals import capture, compare_tracks, page, validate


def part(**fields):
    p = dict.fromkeys(("index order id owner parent role asset left top w h extent span_w span_h "
                       "clip cycles playback effect instance progress pass applied source reason x y "
                       "width height tex_width tex_height frame frames mirror culled available").split(), "")
    p.update(index=0, order=0, id="5.1", owner="5.1", asset="18446744073709551615", source="original",
             left=0, top=0, w=1, h=1, x=0, y=0, width=1, height=1, tex_width=1, tex_height=1,
             frame=0, frames=0, mirror=0, culled=0)
    p.update(fields)
    return p


class Inspector(unittest.TestCase):
    def test_compare_tracks(self):
        base = part()
        hd = dict(base, source="image", tex_width=2, tex_height=2, applied="normal")
        sample = dict(track="HD", label="Tick 7", parts=[hd])
        item = dict(name="example", frames=[sample, dict(track="Classic", label="Tick 7", parts=[base])])
        self.assertEqual(compare_tracks(item, "Classic", "HD"), (1, 1))
        hd["left"] = 1
        with self.assertRaisesRegex(ValueError, r"Tick 7.*object 5\.1, left"):
            compare_tracks(item, "Classic", "HD")
        sample["label"] = "Tick 8"
        with self.assertRaisesRegex(ValueError, "missing sample"):
            compare_tracks(item, "Classic", "HD")

    def test_owner_after_link(self):
        link = part(id="6.1", parent="5.1", source="suppressed", width=0, height=0)
        root = part(order=1, source="whole", extent="1", span_w="2", span_h="1")
        validate([link, root])
        for change in (dict(source="original"), dict(width=1), dict(owner="5.2")):
            with self.subTest(change=change), self.assertRaises(ValueError):
                validate([dict(link, **change), root])
        with self.assertRaises(ValueError):
            validate([link, dict(root, source="original")])

    def test_invalid_identity_and_clocks(self):
        for p in (part(parent="5.1"), part(progress="nan"), part(effect="hit", progress="1.1"),
                  part(frame=1, frames=1), part(source="timed clip", frames=3), part(order=1)):
            with self.subTest(p=p), self.assertRaises(ValueError):
                validate([p])
        with self.assertRaises(ValueError):
            validate([part(), part(order=1)])
        with self.assertRaises(ValueError):
            validate([part(parent="6.1"), part(id="6.1", parent="5.1", order=1)])

    def test_offline_capture(self):
        with tempfile.TemporaryDirectory() as output:
            path = Path(output)
            (path / "frames.tsv").write_text("index\tlabel\twidth\theight\tparts\ttrack\n0\tA\t1\t1\t1\tHD\n")
            row = part(role="</script><script>unexpected()")
            with (path / "parts.tsv").open("w", newline="") as stream:
                writer = csv.DictWriter(stream, row.keys(), delimiter="\t")
                writer.writeheader()
                writer.writerow(row)
            with self.assertRaises(FileNotFoundError):
                capture(path, "example")
            (path / "complete").write_text("1")
            pixels = path / "0.rgba"
            pixels.write_bytes(bytes(4))
            report = capture(path, "example", images=False)
            self.assertNotIn("image", report["frames"][0])
            self.assertEqual(report["frames"][0]["parts"][0]["asset"], row["asset"])
            html = page([capture(path, "example")])
            self.assertIn("data:image/png;base64,iVBOR", html)
            self.assertNotIn(row["role"], html)
            pixels.write_bytes(bytes(3))
            with self.assertRaises(ValueError):
                capture(path, "example", images=False)


if __name__ == "__main__":
    unittest.main()
