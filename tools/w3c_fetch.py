#!/usr/bin/env python3
###############################################################################
# \author (c) Marco Paland (info@paland.com)
#             2026, paland consult, Hannover, Germany
#
# \license The MIT License (MIT)
#
# \brief Fetch the W3C SVG Tiny 1.2 test suite for the svg test bench
# The archive of the suite is downloaded, verified and its tests (svggen/*.svg)
# and reference images (png/*.png) are unpacked. The suite is not part of this
# repository, see http://www.w3.org/Graphics/SVG/Test/ for its license.
#
# usage: python -I tools/w3c_fetch.py [directory]
#        The default directory is test/w3c/suite
#
###############################################################################

import hashlib
import os
import sys
import tarfile
import urllib.request

URL    = "https://www.w3.org/Graphics/SVG/Test/20080912/W3C_SVG_12_TinyTestSuite.tar.gz"
SHA256 = "2203d6f44178cbb3853bdc7abe865f4e7e42506727ecc9e34b408b6f33e2e718"
SIZE   = 38698701


def sha256(path):
    """Get the SHA-256 of a file as hex string"""
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def main():
    here   = os.path.dirname(os.path.abspath(__file__))
    target = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(here, "..", "test", "w3c", "suite")
    os.makedirs(target, exist_ok=True)
    archive = os.path.join(target, os.path.basename(URL))

    if not os.path.isfile(archive) or os.path.getsize(archive) != SIZE:
        print("downloading", URL)
        urllib.request.urlretrieve(URL, archive)
    digest = sha256(archive)
    print("archive", archive, os.path.getsize(archive), "bytes, sha256", digest)
    if os.path.getsize(archive) != SIZE or digest != SHA256:
        print("error: the archive is not the expected one, expected", SIZE, "bytes, sha256", SHA256)
        return 1

    # only the tests and the reference images are unpacked, as plain files inside of the target directory
    count = {"svggen": 0, "png": 0}
    with tarfile.open(archive, "r:gz") as tar:
        for member in tar:
            parts = member.name.replace("\\", "/").split("/")
            if not member.isfile() or len(parts) < 2 or parts[-2] not in count:
                continue
            name = parts[-1]
            if name != os.path.basename(name) or name.startswith(".") or not name.lower().endswith((".svg", ".png")):
                continue
            folder = os.path.join(target, parts[-2])
            os.makedirs(folder, exist_ok=True)
            source = tar.extractfile(member)
            with open(os.path.join(folder, name), "wb") as out:
                out.write(source.read())
            count[parts[-2]] += 1
    print("unpacked", count["svggen"], "tests and", count["png"], "reference images to", target)
    return 0


if __name__ == "__main__":
    sys.exit(main())
