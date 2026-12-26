#!/usr/bin/env python3
"""Validate the versioned DesktopOS app manifest before initramfs staging."""
import argparse
import json
import re
from pathlib import Path

KNOWN_CAPABILITIES = {
    "gui", "events", "vfs.read", "apps.list", "system.info", "clock.read",
    "process.exit", "settings.theme", "settings.timezone", "log.write",
}
APP_ID = re.compile(r"^[a-z][a-z0-9-]{0,31}$")


def validate(path: Path) -> dict:
    manifest = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(manifest, dict) or manifest.get("schema_version") != 1:
        raise ValueError("manifest schema_version must be 1")
    apps = manifest.get("apps")
    if not isinstance(apps, list) or not apps:
        raise ValueError("manifest apps must be a non-empty array")
    seen: set[str] = set()
    autostart = 0
    for index, app in enumerate(apps):
        if not isinstance(app, dict):
            raise ValueError(f"apps[{index}] must be an object")
        for field in ("id", "name", "executable", "icon", "category"):
            if not isinstance(app.get(field), str) or not app[field]:
                raise ValueError(f"apps[{index}].{field} must be a non-empty string")
        app_id = app["id"]
        if not APP_ID.fullmatch(app_id) or app_id in seen:
            raise ValueError(f"apps[{index}].id is invalid or duplicated: {app_id}")
        seen.add(app_id)
        for field in ("executable", "icon"):
            if (not app[field].startswith("/") or app[field] == "/" or
                    app[field].endswith("/") or ".." in Path(app[field]).parts):
                raise ValueError(f"apps[{index}].{field} must be an absolute safe path")
        capabilities = app.get("capabilities")
        if (not isinstance(capabilities, list) or
                any(not isinstance(cap, str) or cap not in KNOWN_CAPABILITIES
                    for cap in capabilities) or len(set(capabilities)) != len(capabilities)):
            raise ValueError(f"apps[{index}].capabilities contains an invalid or repeated capability")
        if not isinstance(app.get("autostart"), bool):
            raise ValueError(f"apps[{index}].autostart must be boolean")
        autostart += app["autostart"]
    if autostart > 1:
        raise ValueError("at most one app may autostart")
    shortcuts = manifest.get("start_menu")
    if not isinstance(shortcuts, list) or not shortcuts or len(shortcuts) > 4:
        raise ValueError("manifest start_menu must contain 1 to 4 shortcuts")
    shortcut_ids: set[str] = set()
    for index, shortcut in enumerate(shortcuts):
        if not isinstance(shortcut, dict):
            raise ValueError(f"start_menu[{index}] must be an object")
        shortcut_id = shortcut.get("id")
        label = shortcut.get("label")
        app_id = shortcut.get("app_id")
        if (not isinstance(shortcut_id, str) or not APP_ID.fullmatch(shortcut_id) or
                shortcut_id in shortcut_ids):
            raise ValueError(f"start_menu[{index}].id is invalid or duplicated")
        if (not isinstance(label, str) or not label or len(label) >= 32 or
                not label.isascii() or any(ord(char) < 0x20 for char in label)):
            raise ValueError(f"start_menu[{index}].label must be 1 to 31 printable ASCII bytes")
        if not isinstance(app_id, str) or app_id not in seen:
            raise ValueError(f"start_menu[{index}].app_id must reference a declared app")
        shortcut_ids.add(shortcut_id)
    return manifest


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--copy-to", type=Path)
    args = parser.parse_args()
    manifest = validate(args.manifest)
    if args.copy_to:
        args.copy_to.parent.mkdir(parents=True, exist_ok=True)
        args.copy_to.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n",
                                encoding="utf-8")
    print(f"Validated app manifest: schema={manifest['schema_version']} apps={len(manifest['apps'])}")


if __name__ == "__main__":
    main()
