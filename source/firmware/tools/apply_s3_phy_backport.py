"""Version/hash-bound Arduino 2.0.6 S3 PHY backport. Never performs device I/O."""
from pathlib import Path
import hashlib
import json


def apply_backport(framework, manifest, evidence=None):
    framework, manifest = Path(framework), Path(manifest)
    spec = json.loads(manifest.read_text(encoding="utf-8"))
    package = json.loads((framework / "package.json").read_text(encoding="utf-8"))
    if spec.get("schema") != 1 or package.get("name") != spec["package"] or package.get("version") != spec["packageVersion"]:
        raise RuntimeError("S3 PHY backport: unsupported framework package/version")
    digest = lambda data: hashlib.sha256(data).hexdigest()
    header = framework / spec["halHeader"]
    if digest(header.read_bytes()) != spec["halHeaderSha256"]:
        raise RuntimeError("S3 PHY backport: HAL header hash mismatch")
    target = framework / spec["target"]
    raw = target.read_bytes()
    before = digest(raw)
    if before == spec["beforeSha256"]:
        updated = raw
        for edit in spec["edits"]:
            old, new = edit["before"].encode("utf-8"), edit["after"].encode("utf-8")
            if updated.count(old) != 1:
                raise RuntimeError("S3 PHY backport: patch anchor mismatch")
            updated = updated.replace(old, new)
        if digest(updated) != spec["afterSha256"]:
            raise RuntimeError("S3 PHY backport: proposed patched hash mismatch")
        target.write_bytes(updated)
        action = "APPLIED"
    elif before == spec["afterSha256"]:
        action = "ALREADY_APPLIED"
    else:
        raise RuntimeError("S3 PHY backport: unknown framework source; refusing overwrite")
    after = digest(target.read_bytes())
    if after != spec["afterSha256"]:
        raise RuntimeError("S3 PHY backport: written source verification failed")
    record = dict(package=package["name"], packageVersion=package["version"],
                  action=action, upstreamReference=spec["upstreamReference"],
                  originalSha256=spec["beforeSha256"], patchedSha256=after,
                  manifestSha256=digest(manifest.read_bytes()), halHeaderSha256=spec["halHeaderSha256"])
    if evidence:
        evidence = Path(evidence)
        evidence.parent.mkdir(parents=True, exist_ok=True)
        evidence.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    return record


if "Import" in globals():
    Import("env")
    framework_dir = env.PioPlatform().get_package_dir("framework-arduinoespressif32")
    if not framework_dir:
        raise RuntimeError("S3 PHY backport: framework package missing")
    result = apply_backport(framework_dir,
        Path(env.subst("$PROJECT_DIR")) / "patches/arduino-2.0.6-s3-phy.json",
        Path(env.subst("$BUILD_DIR")) / "framework-phy-backport.json")
    print("PussyKit S3 PHY backport: " + result["action"] + " " + result["patchedSha256"])
