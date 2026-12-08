# ouster_nav_tools_ws

Ouster + Nav2 + Autoware CenterPoint visualization workspace.

## First-time setup

Clone the workspace with its first-party submodules:

```bash
git clone --recurse-submodules --jobs 4 \
  https://github.com/WilliamFlinchbaugh/ouster_nav_tools_ws.git ~/ouster_nav_tools_ws
cd ~/ouster_nav_tools_ws
```

If the repository was cloned without submodules, initialize them:

```bash
git submodule update --init --recursive
```

Then follow `SETUP.md` for host setup, CenterPoint installation, and builds.
Autoware (`src/autoware`, `src/core`, `src/universe`, etc.) is installer-managed
and is intentionally not part of this repository.

## Updating

```bash
cd ~/ouster_nav_tools_ws
./update.sh
```

The update script pulls the root repository and updates the pinned submodules.
After updating, rebuild with:

```bash
bash src/nav_launcher/scripts/build_nav_stack.sh
```
