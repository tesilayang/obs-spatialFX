"""Verify the shared local asset store without network access."""
from pathlib import Path
import hashlib, json

ROOT = Path(__file__).resolve().parents[1]
manifest = json.loads((ROOT / "shared/assets-manifest.json").read_text(encoding="utf-8"))
failed = False
for asset in manifest["assets"]:
    path = ROOT / asset["path"]
    if not path.exists():
        print("MISSING", asset["id"], path)
        failed = True
        continue
    with path.open('rb') as stream:
        actual = hashlib.file_digest(stream, 'sha256').hexdigest()
    if actual != asset["sha256"]:
        print("FAIL", asset["id"], actual)
        failed = True
    else:
        print("PASS", asset["id"], actual)
if failed:
    raise SystemExit(1)
