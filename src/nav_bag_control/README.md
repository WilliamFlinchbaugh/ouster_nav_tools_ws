# nav_bag_control

RViz panel for recording and replaying ROS 2 bags without a terminal.

## Build

The package is built as part of the normal workspace build:

```bash
bash src/nav_launcher/scripts/build_nav_stack.sh
```

## Use

The panel is included in `nav_launcher/rviz/config.rviz` as **Bag Control**.
Recordings are saved under `${OUSTER_NAV_TOOLS_WS_ROOT:-$HOME/ouster_nav_tools_ws}/bags/`.

- **Ouster point cloud only** records `/ouster/points`.
- **All topics** records every non-hidden topic, which is useful for full-system replay.
- **Play in this window** sends a selected bag to the currently running RViz/system.
- **Open full-system replay** starts Nav2, traversability, CenterPoint, RViz, and bag playback in a new window.
- **Open RViz-only replay** starts RViz, static TF publishers, and bag playback without the processing nodes.
