"""Check the four delivered generations and print their measured costs. Run with Python 3."""
from pathlib import Path
import hashlib
import json
import re

family = Path(__file__).resolve().parents[1]
project = family.parents[1]


def read(path):
    return json.loads(path.read_bytes())


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def audit(g):
    named = family / f"G{g}"
    model = named if g != 1 else family.parent / "Explorer"
    checks = named / "Checks"
    spec = read(model / "Exports/Explorer_Assembly.json")
    geometry = read(model / "Checks/Geometry.json")
    native = read(model / "Checks/Unreal_Import.json")
    profile = read(checks / "MasterProfile.json")
    cook = read(checks / "Android_Cook.json")
    gpu = read(checks / "MacMetalAsset.json")
    region = "Explorer" if g == 1 else f"ExplorerFamily/G{g}"
    assets = project / "Content/Vehicles" / region
    assert (named / f"ODYSSEY_Explorer_G{g}_Master.blend").is_file()
    assert set(native) == set(spec["parts"]) and len(native) == 47 and len(spec["sockets"]) == 11
    assert geometry["walk"]["passed"] and all(p["passed"] for p in geometry["pilot_view"])
    assert all(len(probes) == 9 and not any(x["blockers"] for x in probes)
               for probes in profile["display_probes"].values())
    assert len(profile["display_probes"]) == 3
    for i, level in enumerate(read(model / "Checks/Exchange.json")):
        assert level["sha256"] == digest(model / f"Exports/Explorer_LOD{i}.glb")
        assert level["rigid_meshes"] == 47 and level["triangles_below_1e-12_square_metres"] == 0
        assert level["triangles"] == geometry["lod_triangles"][i]
        if i >= 2:
            assert level["materials"] == 2 and level["material_sections"] == 47
    assert set(cook["packages"]) == {"/Game/" + f.relative_to(project / "Content").with_suffix("").as_posix()
                                    for f in assets.rglob("*.uasset")}
    assert len(cook["packages"]) == 65 and cook["errors"] == 0
    assert cook["cooked_asset_files"] == 65 and cook["cooked_payload_bytes"] > 0
    assert gpu["samples_per_view"] == 256 and gpu["generation"] == g
    for level in (2, 3):
        run = gpu[f"lod{level}"]
        assert run["triangles"] == geometry["lod_triangles"][level] and run["draws"] == 47
        for view in ("exterior", "pilot"):
            assert run[view]["covered_pixels"] > 1000
            assert 0 < run[view]["gpu_pass_ms_p50"] <= run[view]["gpu_pass_ms_p95"]
    for part, entry in native.items():
        signature = hashlib.sha256(b"Explorer static mesh v3")
        for i in range(4):
            signature.update((model / f"Interchange/LOD{i}/SM_{part}.fbx").read_bytes())
        signature.update(json.dumps(spec["parts"][part], sort_keys=True).encode())
        if part == "PressureVessel":
            signature.update(json.dumps(spec["sockets"], sort_keys=True).encode())
        assert signature.hexdigest() == entry["source_sha256"], (g, part)
        assert entry["sections"][2:] == [1, 1] and entry["android_min_lod"] == 2
        assert entry["bounds_error_cm"] < .1
    for name in ("ExplorerTraversal", "LanderLanding"):
        test = read(checks / (name + ".json"))["test"]
        assert test["state"] == "Success" and test["errors"] == 0
    events = [e["event"]["message"] for e in read(checks / "ExplorerTraversal.json")["test"]["entries"]]
    resource = next(msg for msg in events if f"Explorer G{g} native mesh resources" in msg)
    ticks = next(msg for msg in events if f"Explorer G{g} traversal tick intervals" in msg)
    assert "47 unique parts" in resource
    assert all((family / f"Comparison/G{g}" / (view + ".jpg")).is_file()
               for view in ("Front_Three_Quarter", "Side", "Rear", "Pilot"))
    return dict(generation=g, triangles=geometry["lod_triangles"], clear_window_samples=profile["visible_samples"],
                window_samples=profile["samples"], clear_display_samples=27,
                actor_mesh_resource_bytes=int(re.search(r"(\d+) bytes", resource).group(1)),
                nullrhi_ticks=ticks, android_payload_bytes=cook["cooked_payload_bytes"],
                native_lod2_triangles=sum(x["triangles"][2] for x in native.values()),
                mac_metal_lod2_exterior_p95_ms=gpu["lod2"]["exterior"]["gpu_pass_ms_p95"],
                mac_metal_lod2_pilot_p95_ms=gpu["lod2"]["pilot"]["gpu_pass_ms_p95"],
                android_packages=len(cook["packages"]), android_cook_warnings=cook["warnings"])


if __name__ == "__main__":
    frozen = read(family / "G1/Checks/Baseline.json")
    for name, sha in frozen["frozen"].items():
        assert digest(project / name) == sha, name
    assert digest(family / "G1/ODYSSEY_Explorer_G1_Master.blend") == frozen["master_sha256"]
    print(json.dumps([audit(n) for n in range(1, 5)], indent=2))
