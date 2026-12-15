"""Offline tests for scripts/dependency_sources.py (run: python -I scripts/test_dependency_sources.py)."""
import io
import os
import pathlib
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dependency_sources as ds  # noqa: E402


def make_tar(path, files, mode="w:gz", mtime=0):
    with tarfile.open(path, mode) as archive:
        for name, data in files.items():
            info = tarfile.TarInfo("proj-1.0/" + name)
            info.size = len(data)
            info.mtime = mtime
            archive.addfile(info, io.BytesIO(data))


FILES = {"a.c": b"int a;", "dir/b.c": b"int b;"}


class DependencySourcesTest(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.dir = pathlib.Path(self._tmp.name)
        self.src = self.dir / "src.tar.gz"
        make_tar(self.src, FILES)
        self.entry = {"name": "proj.tar.gz", "url": self.src.as_uri(), "content_sha256": ds.content_digest(self.src)}

    def tearDown(self):
        self._tmp.cleanup()

    def test_good_archive_passes(self):
        self.assertIsNone(ds.check(self.src, self.entry))

    def test_repacked_archive_with_same_content_passes(self):
        # GitHub may change timestamps or compression without changing a single source file.
        again = self.dir / "again.tar.xz"
        make_tar(again, FILES, mode="w:xz", mtime=12345)
        self.assertNotEqual(ds.file_sha256(self.src), ds.file_sha256(again))
        self.assertIsNone(ds.check(again, self.entry))

    def test_changed_content_fails(self):
        other = self.dir / "other.tar.gz"
        make_tar(other, {**FILES, "a.c": b"int evil;"})
        self.assertIn("content", ds.check(other, self.entry))

    def test_truncated_archive_fails(self):
        cut = self.dir / "cut.tar.gz"
        cut.write_bytes(self.src.read_bytes()[:-20])
        self.assertIn("not a complete archive", ds.check(cut, self.entry))

    def test_html_error_page_fails(self):
        page = self.dir / "page.tar.gz"
        page.write_bytes(b"<html>rate limited</html>")
        self.assertIn("not a complete archive", ds.check(page, self.entry))

    def test_pinned_archive_hash_is_enforced(self):
        entry = {**self.entry, "archive_sha256": "0" * 64}
        self.assertIn("archive SHA-256", ds.check(self.src, entry))

    def test_fetch_writes_verified_archive_and_sums(self):
        out = self.dir / "out"
        ds.fetch(str(out), [self.entry])
        self.assertEqual(sorted(os.listdir(out)), ["SHA256SUMS-dependency-sources.txt", "proj.tar.gz"])
        ds.verify(str(out), [self.entry])

    def test_failed_download_leaves_no_part_file_and_blesses_nothing(self):
        out = self.dir / "out"
        ds.fetch(str(out), [self.entry])
        (out / "proj.tar.gz").write_bytes(b"broken")
        bad = {**self.entry, "url": (self.dir / "missing.tar.gz").as_uri()}
        with self.assertRaises(SystemExit):
            ds.fetch(str(out), [bad])
        self.assertFalse((out / "proj.tar.gz.part").exists())
        with self.assertRaises(SystemExit):
            ds.verify(str(out), [self.entry])

    def test_wrong_download_is_not_kept(self):
        out = self.dir / "out"
        wrong = self.dir / "wrong.tar.gz"
        make_tar(wrong, {"a.c": b"different"})
        with self.assertRaises(SystemExit):
            ds.fetch(str(out), [{**self.entry, "url": wrong.as_uri()}])
        self.assertEqual([n for n in os.listdir(out)], [])

    def test_verify_rejects_extra_and_missing_files(self):
        out = self.dir / "out"
        ds.fetch(str(out), [self.entry])
        (out / "stray.txt").write_text("x")
        with self.assertRaises(SystemExit):
            ds.verify(str(out), [self.entry])
        (out / "stray.txt").unlink()
        (out / "proj.tar.gz").unlink()
        with self.assertRaises(SystemExit):
            ds.verify(str(out), [self.entry])

    def test_real_manifest_is_well_formed(self):
        names = set()
        for entry in ds.load_manifest():
            self.assertRegex(entry["content_sha256"], r"^[0-9a-f]{64}$")
            self.assertTrue(entry["url"].startswith("https://"))
            self.assertNotIn(entry["name"], names)
            names.add(entry["name"])


if __name__ == "__main__":
    unittest.main()
