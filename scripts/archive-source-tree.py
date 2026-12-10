"""Archive a committed Git tree and the exact revisions of its nested submodules."""

import argparse
import os
import shutil
import subprocess
import tempfile
from pathlib import Path, PurePosixPath
from zipfile import ZIP_DEFLATED, ZipFile


def git(repo, *args):
    return subprocess.check_output(("git", "-C", str(repo), *args))


def source_trees(repo, commit, prefix=""):
    yield repo, commit, prefix
    for entry in git(repo, "ls-tree", "-rz", commit).split(b"\0"):
        if not entry:
            continue
        metadata, relative = entry.split(b"\t", 1)
        mode, _, revision = metadata.split()
        if mode != b"160000":
            continue
        path = PurePosixPath(relative.decode("utf-8"))
        child = repo.joinpath(*path.parts).resolve()
        if not child.is_relative_to(repo) or not (child / ".git").exists():
            raise ValueError(f"Initialize the required submodule: {prefix}{path}")
        yield from source_trees(child, revision.decode("ascii"), f"{prefix}{path}/")


def archive_source(repo, commit, prefix, output):
    trees = list(source_trees(repo, commit))
    with tempfile.TemporaryDirectory(prefix=".source-", dir=output.parent) as directory:
        temp = Path(directory)
        archive = temp / "result.zip"
        part = temp / "part.zip"
        with ZipFile(archive, "w", compression=ZIP_DEFLATED) as combined:
            combined.comment = commit.encode("ascii")
            written = set()
            for tree_repo, revision, tree_prefix in trees:
                git(tree_repo, "archive", "--format=zip", f"--prefix={prefix}{tree_prefix}",
                    "-o", str(part), revision)
                with ZipFile(part) as contents:
                    for entry in contents.infolist():
                        if entry.filename in written:
                            if entry.is_dir():
                                continue
                            raise ValueError(f"Duplicate archive entry: {entry.filename}")
                        written.add(entry.filename)
                        with contents.open(entry) as reader, combined.open(entry, "w") as writer:
                            shutil.copyfileobj(reader, writer)
        os.replace(archive, output)
    for _, revision, tree_prefix in trees[1:]:
        print(f"{revision}  {tree_prefix.rstrip('/')}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", required=True, type=Path)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--prefix", required=True)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    archive_source(args.repo.resolve(), args.commit, args.prefix, args.output.resolve())
