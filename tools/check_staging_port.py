"""Run gui2d28 port regressions with the combined Open-XY SDK checkout."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def check_guarded_return(root, sdk, work, flags, platform):
    # Reuse the SDK's track-control fixture. Redirect only stock address lookup
    # to its stand-in, as the SDK's own test_real_platform_adapter does.
    sys.path.insert(0, str(sdk.parent))
    from tooling.adapters import generate_screen_order

    fixture = work / "guarded"
    fixture.mkdir()
    platform_dir = sdk.parent / platform
    stock = (platform_dir / "stock.hpp").read_text()
    stock = stock.replace("typedef __UINTPTR_TYPE__ Address;",
                          "typedef __UINTPTR_TYPE__ Address;\nAddress host_stock_address(Address);")
    for pointer in ("T*", "const volatile u32*", "const volatile unsigned char*"):
        stock = stock.replace(f"reinterpret_cast<{pointer}>(address)",
                              f"reinterpret_cast<{pointer}>(host_stock_address(address))")
    (fixture / "stock.hpp").write_text(stock)
    (fixture / "track_control.cpp").write_bytes((platform_dir / "track_control.cpp").read_bytes())
    (fixture / "track_control_fixture.cpp").write_bytes(
        (sdk.parent / "tests/fixtures/track_control.cpp").read_bytes())
    stock_fixture = (fixture / "track_control_fixture.cpp").read_text()
    signature = "Address opxy::platform::host_stock_address("
    if stock_fixture.count(signature) != 1:
        raise ValueError("SDK stock fixture address boundary changed")
    # The combined fixture links the real synth-controls translation unit,
    # which supplies the turn hook pointer itself.
    for stub in ("void (*sdk_control_activity)(opxy::u32, opxy::u32, opxy::u32, bool) = nullptr;",
                 "bool (*sdk_control_turn)(u32, u32, const i32*) = nullptr;",
                 "void sdk_send_refresh() {}"):
        if stock_fixture.count(stub) != 1:
            raise ValueError(f"SDK synth-controls stand-in changed: {stub}")
        stock_fixture = stock_fixture.replace(stub, "")
    for name in ("synth_controls.cpp", "drum_lock_store.hpp"):
        (fixture / name).write_bytes((platform_dir / name).read_bytes())
    (fixture / "song_platform_fixture.cpp").write_text(
        stock_fixture.replace(signature, "Address opxy::platform::fixture_stock_address("))
    generate_screen_order(fixture)
    binary = fixture / "guarded_return"
    subprocess.run([*flags, "-I", fixture, "-I", platform_dir,
                    root / "tests/integration/guarded_return.cpp", fixture / "screen_order.cpp",
                    "-o", binary], check=True)
    subprocess.run([binary], check=True)
    integration = root / "tests/integration"
    binary = fixture / "controller_writes"
    subprocess.run([*flags, "-I", fixture, "-I", platform_dir,
                    integration / "controller_writes.cpp",
                    integration / "controller_probe.cpp", integration / "project_probe.cpp", fixture / "synth_controls.cpp",
                    fixture / "screen_order.cpp", "-o", binary], check=True)
    subprocess.run([binary, root / "tests/fixtures/gui2d28-slot16b.mab"], cwd=fixture, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path, help="Open-XY SDK with the controller capabilities used by Morph")
    parser.add_argument("--cxx", default=os.environ.get("CXX", "c++"))
    parser.add_argument("--guarded-writes", action="store_true", help=argparse.SUPPRESS)  # v3 CLI
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    machine = root / "machine/morphcapture"
    sdk = args.sdk.resolve() / "sdk"
    platform = Path("sdk/platform/opxy-1.2.1")
    flags = [args.cxx, "-std=c++17", "-O2", "-fsanitize=undefined",
             "-fno-sanitize-recover=undefined", "-I", sdk / "include", "-I", machine]
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        sources = [*sorted((root / "tests").glob("*.cpp")), *sorted((machine / "tests").glob("*.cpp")),
                   machine / "test10_order.cpp"]
        for source in sources:
            includes = ["-I", sdk.parent / platform]
            binary = work / source.stem
            subprocess.run([*flags, *includes, source, "-o", binary], check=True)
            subprocess.run([binary], check=True)
        check_guarded_return(root, sdk, work, flags, platform)
        subprocess.run([sys.executable, machine / "tests/sensitivity_artwork.py"], check=True)
        print(f"PASS: {len(sources)} machine programs, two platform integration programs, and artwork.")


if __name__ == "__main__":
    main()
