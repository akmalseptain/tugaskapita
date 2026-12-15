#!/usr/bin/env python3
"""Skrip sekali jalan untuk mengatur username/repo GitHub di seluruh proyek OTA."""

import pathlib
import re
import sys


def main() -> int:
    if len(sys.argv) != 2 or "/" not in sys.argv[1]:
        print("Penggunaan: python3 set_repo.py <username>/<nama-repo>")
        print("Contoh    : python3 set_repo.py akmal/smart-parking-ota")
        return 1

    target = sys.argv[1].strip().strip("/")
    parts = target.split("/")
    if len(parts) != 2 or not parts[0] or not parts[1]:
        print("Error: format harus <username>/<nama-repo>.")
        return 1

    owner, repo = parts
    root = pathlib.Path(__file__).resolve().parent

    updates = [
        (
            root / "ota" / "version.json",
            lambda s: re.sub(
                r"https://github\.com/[^/]+/[^/]+/releases/download/",
                f"https://github.com/{owner}/{repo}/releases/download/",
                s,
            ),
        ),
        (
            root / "firmware" / "SmartParking_GitHub_OTA.ino",
            lambda s: re.sub(
                r'(#define\s+GITHUB_REPO\s+)"[^"]+"',
                rf'\1"{repo}"',
                re.sub(
                    r'(#define\s+GITHUB_OWNER\s+)"[^"]+"',
                    rf'\1"{owner}"',
                    s,
                ),
            ),
        ),
        (
            root / "simulation" / "wokwi" / "sketch.ino",
            lambda s: re.sub(
                r'(#define\s+DEFAULT_GITHUB_REPO\s+)"[^"]+"',
                rf'\1"{repo}"',
                re.sub(
                    r'(#define\s+DEFAULT_GITHUB_OWNER\s+)"[^"]+"',
                    rf'\1"{owner}"',
                    s,
                ),
            ),
        ),
        (
            root / "simulation" / "live_simulator" / "index.html",
            lambda s: re.sub(
                r'(id="repoInput"[^>]*value=)"[^"]+"',
                rf'\1"{owner}/{repo}"',
                s,
            ),
        ),
    ]

    for path, transform in updates:
        if not path.exists():
            print(f"[SKIP] Tidak ditemukan: {path}")
            continue
        original = path.read_text(encoding="utf-8")
        updated = transform(original)
        if updated != original:
            path.write_text(updated, encoding="utf-8")
            print(f"[OK] Diperbarui -> {path.relative_to(root)}")
        else:
            print(f"[OK] Sudah sesuai -> {path.relative_to(root)}")

    print(f"\nSelesai! Semua konfigurasi OTA sekarang mengarah ke: https://github.com/{owner}/{repo}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
