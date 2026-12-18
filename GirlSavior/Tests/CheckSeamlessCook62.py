"""Audit Step 62 cook policy and optionally inventory a matching filesystem cook."""
import argparse
from pathlib import Path
import re

PROJECT = Path(__file__).resolve().parents[1]
DEVELOPER = "/Game/DeveloperExpeditions"


def require(condition, detail):
    if not condition:
        raise SystemExit(detail)


def values(config, operation, key, field):
    return set(re.findall(rf'^\s*{re.escape(operation)}{key}=\({field}="([^"]+)"\)\s*$',
                          config, flags=re.MULTILINE))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", choices=("default", "DevelopmentCook"), default="default")
    parser.add_argument("--cooked-content", type=Path, help="Cooked/Windows/GirlSavior/Content")
    args = parser.parse_args()
    stock = (PROJECT / "Config/DefaultGame.ini").read_text(encoding="utf-8-sig")
    development = (PROJECT / "Config/Custom/DevelopmentCook/DefaultGame.ini").read_text(encoding="utf-8-sig")
    engine = (PROJECT / "Config/DefaultEngine.ini").read_text(encoding="utf-8-sig")
    require(re.findall(r"^GameDefaultMap=(.+)$", engine, re.MULTILINE) == ["/Game/Maps/MainMenu.MainMenu"],
            "Default gameplay startup must resolve MainMenu")
    default_maps = values(stock, "+", "MapsToCook", "FilePath")
    extra_maps = values(development, "+", "MapsToCook", "FilePath")
    removed_maps = values(development, "-", "MapsToCook", "FilePath")
    required_maps = {"/Game/Maps/" + name for name in ("MainMenu", "SeamlessWorld", "SeamlessCamp")}
    required_maps.update(f"/Game/Maps/Passages/{name}Shell" for name in
                         ("Gathering", "Liora", "Ida", "Saira", "Hunt", "Recon", "Borderland", "Vault", "Guardroom"))
    require(required_maps <= default_maps, f"Missing default campaign maps: {sorted(required_maps - default_maps)}")
    require(not required_maps & removed_maps, "Development profile removes campaign maps")
    require(not extra_maps & default_maps, "Development-only fixture maps also explicitly listed in default")
    require(DEVELOPER in values(stock, "+", "DirectoriesToNeverCook", "Path") and
            DEVELOPER not in values(stock, "+", "DirectoriesToAlwaysCook", "Path"),
            "Default cook must exclude DeveloperExpeditions")
    require(DEVELOPER in values(development, "-", "DirectoriesToNeverCook", "Path") and
            DEVELOPER in values(development, "+", "DirectoriesToAlwaysCook", "Path"),
            "DevelopmentCook must explicitly opt in to DeveloperExpeditions")
    print(f"GS62 CONFIG PASS default_maps={len(default_maps)} development_additions={sorted(extra_maps)}")

    if args.cooked_content is None:
        return
    root = args.cooked_content
    require(root.is_dir(), f"Cooked Content directory does not exist: {root}")
    cooked_maps = {"/Game/" + path.relative_to(root).with_suffix("").as_posix() for path in root.rglob("*.umap")}
    cooked_assets = {"/Game/" + path.relative_to(root).with_suffix("").as_posix() for path in root.rglob("*.uasset")}
    # Assembly catalogs validate these soft world references with DoesPackageExist.
    # An explicit DevelopmentCook entry does not imply exclusion from the default cook.
    identities = {"/Game/Maps/TestMaps/" + name + "Generated" for name in
                  ("AbandonedGuardroom", "HuntStonebreaker", "ReconnaissanceBorderland", "RescueLiora", "RescueIda", "RescueSaira",
                   "ResourceGathering", "ResourceGatheringBorderland", "SupplyVault")}
    require(identities <= extra_maps, "The DevelopmentCook list lost a saved assembly destination")
    require((cooked_maps & identities) == identities, "Missing a saved assembly destination")
    expected = default_maps
    if args.profile == "DevelopmentCook":
        expected = (default_maps - removed_maps) | extra_maps
    require(expected <= cooked_maps, f"Missing cooked maps: {sorted(expected - cooked_maps)}")
    require("/Game/Data/DataAssets/Expeditions/DA_ExpeditionCatalog" in cooked_assets,
            "Missing cooked campaign catalog")
    forbidden = {package for package in cooked_maps | cooked_assets if package.startswith("/Game/Archive/")}
    if args.profile == "default":
        forbidden.update(cooked_maps & (extra_maps - identities))
        forbidden.update(cooked_maps - default_maps - identities)
        forbidden.update(package for package in cooked_maps | cooked_assets if package.startswith(DEVELOPER + "/"))
    else:
        require(DEVELOPER + "/FixedTestExpedition" in cooked_maps and
                DEVELOPER + "/DA_Expedition_FixedTest" in cooked_assets,
                "Development cook is missing Fixed Test Expedition controls")
    require(not forbidden, f"Unexpected cooked packages: {sorted(forbidden)}")
    print(f"GS62 FILESYSTEM COOK PASS profile={args.profile} maps={len(cooked_maps)} assets={len(cooked_assets)}")
    for package in sorted(cooked_maps):
        print(f"GS62 COOKED MAP {package}")


if __name__ == "__main__":
    main()
