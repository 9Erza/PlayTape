#!/usr/bin/env python3
"""REL-01/REL-18: fetch and verify the source archives of the prebuilt GPL/LGPL/MPL libraries.

  dependency_sources.py fetch  OUTDIR   download what is missing or broken, then write the checksum file
  dependency_sources.py verify OUTDIR   fail unless OUTDIR holds exactly the manifest's archives, all intact
  dependency_sources.py digest FILE     print the content digest of one archive (for a new manifest entry)

The manifest is docs/playtape/release/dependency-sources.json. Every archive is checked by its *content digest*:
SHA-256 over the sorted (path, file SHA-256) list inside the tarball. GitHub builds archives on demand and does not
promise the same bytes twice, so only archives with a stable origin (Qt, LAME) also pin `archive_sha256`.
Downloads go to NAME.part, are verified, and only then renamed, so a cut connection never leaves a "good" file.
"""
import hashlib
import json
import os
import sys
import tarfile
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANIFEST = os.path.join(ROOT, "docs", "playtape", "release", "dependency-sources.json")
SUMS_NAME = "SHA256SUMS-dependency-sources.txt"


def file_sha256(path):
    with open(path, "rb") as handle:
        return stream_sha256(handle)


def stream_sha256(data):
    digest = hashlib.sha256()
    for block in iter(lambda: data.read(1 << 20), b""):
        digest.update(block)
    return digest.hexdigest()


def member_line(archive, member):
    """One digest line per file or symlink, with the archive's top folder stripped; None for anything else."""
    name = member.name.split("/", 1)[-1] if "/" in member.name else ""
    if member.isfile():
        return f"{stream_sha256(archive.extractfile(member))} {name}"
    if member.issym():
        return f"link:{member.linkname} {name}"
    return None


def content_digest(path):
    """Digest of what is inside the tarball; reads every byte, so a truncated archive raises."""
    with tarfile.open(path, "r:*") as archive:
        lines = [line for line in map(lambda m: member_line(archive, m), archive) if line]
        # The tar end marker comes before the compressor's checksum trailer; read on so a cut-off trailer raises.
        while archive.fileobj.read(1 << 20):
            pass
    if not lines:
        raise ValueError("archive holds no files")
    return hashlib.sha256("\n".join(sorted(lines)).encode("utf-8")).hexdigest()


def check(path, entry):
    """Returns an error text, or None when the archive matches its manifest entry."""
    try:
        if entry.get("archive_sha256") and file_sha256(path) != entry["archive_sha256"]:
            return "archive SHA-256 differs from the manifest"
        if content_digest(path) != entry["content_sha256"]:
            return "content digest differs from the manifest"
    except (tarfile.TarError, EOFError, OSError, ValueError) as error:
        return f"not a complete archive ({error})"
    return None


def load_manifest(path=MANIFEST):
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)["sources"]


def download(url, target):
    request = urllib.request.Request(url, headers={"User-Agent": "curl/8"})  # SourceForge sends HTML to browsers
    with urllib.request.urlopen(request, timeout=120) as response, open(target, "wb") as out:
        while True:
            block = response.read(1 << 20)
            if not block:
                break
            out.write(block)


def write_sums(outdir, sources):
    lines = [f"{file_sha256(os.path.join(outdir, s['name']))}  {s['name']}" for s in sources]
    with open(os.path.join(outdir, SUMS_NAME), "w", encoding="ascii", newline="\n") as handle:
        handle.write("\n".join(lines) + "\n")


def fetch_one(entry, outdir):
    """Makes sure outdir holds a good copy of the entry; returns an error text or None."""
    final = os.path.join(outdir, entry["name"])
    part = final + ".part"
    if os.path.exists(final) and check(final, entry) is None:
        return None
    print(f"Downloading {entry['name']}")
    try:
        download(entry["url"], part)
        error = check(part, entry)
        if error is None:
            os.replace(part, final)
            return None
    except OSError as problem:
        error = f"download failed ({problem})"
    if os.path.exists(part):
        os.remove(part)
    return error


def fetch(outdir, sources):
    os.makedirs(outdir, exist_ok=True)
    results = [(entry["name"], fetch_one(entry, outdir)) for entry in sources]
    failed = [f"{name}: {error}" for name, error in results if error]
    if failed:
        raise SystemExit("Not published-ready:\n  " + "\n  ".join(failed))
    write_sums(outdir, sources)
    print(f"Done: {len(sources)} archives verified, {SUMS_NAME} written")


def name_problems(outdir, sources):
    expected = {s["name"] for s in sources} | {SUMS_NAME}
    present = set(os.listdir(outdir)) if os.path.isdir(outdir) else set()
    return [f"{n}: missing" for n in sorted(expected - present)] + [
        f"{n}: not in the manifest" for n in sorted(present - expected)]


def archive_problems(outdir, sources):
    paths = [(entry, os.path.join(outdir, entry["name"])) for entry in sources]
    errors = [(entry["name"], check(path, entry)) for entry, path in paths if os.path.exists(path)]
    return [f"{name}: {error}" for name, error in errors if error]


def sums_problems(outdir, sources):
    sums = os.path.join(outdir, SUMS_NAME)
    if not os.path.exists(sums):
        return []
    with open(sums, encoding="ascii") as handle:
        listed = dict(line.split("  ", 1)[::-1] for line in handle.read().splitlines() if line)
    existing = [s["name"] for s in sources if os.path.exists(os.path.join(outdir, s["name"]))]
    return [f"{n}: {SUMS_NAME} does not match the file" for n in existing
            if listed.get(n) != file_sha256(os.path.join(outdir, n))]


def verify(outdir, sources):
    problems = name_problems(outdir, sources) + archive_problems(outdir, sources) + sums_problems(outdir, sources)
    if problems:
        raise SystemExit("Dependency sources are not releasable:\n  " + "\n  ".join(problems))
    print(f"Dependency sources OK: {len(sources)} archives")


def main(argv):
    if len(argv) == 3 and argv[1] == "digest":
        print(content_digest(argv[2]))
    elif len(argv) == 3 and argv[1] in ("fetch", "verify"):
        {"fetch": fetch, "verify": verify}[argv[1]](argv[2], load_manifest(os.environ.get("PT_SOURCES_MANIFEST", MANIFEST)))
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
