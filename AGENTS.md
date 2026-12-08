# Repository Guidelines

## Project Structure & Module Organization

`~/ouster_nav_tools_ws` is a ROS 2 Jazzy colcon workspace for an Ouster/Nav2/Autoware visualization stack.

- `src/nav_launcher/` — first-party `ament_python` package: launch files in `launch/`, nodes in `nav_launcher/node/`, configs in `config/`, RViz setup in `rviz/`, helper scripts in `scripts/`, and tests in `test/`.
- `src/Traversability/` — first-party `ament_cmake` package `traversability_gridmap`: C++ sources in `src/`, headers in `include/`, launch files in `launch/`.
- `src/autoware/`, `src/universe/`, `src/core/`, `src/sensor_component/`, `src/launcher/` — vendored Autoware sources; do not edit unless required.
- `resources/centerpoint/` — ONNX models, TensorRT engines, and parameter YAMLs. `resources/*.pcd` are sample clouds.
- `SETUP.md` — authoritative setup guide.
- `build/`, `install/`, `log/` — generated artifacts; never commit them.

## Build, Test, and Development Commands

```bash
source /opt/ros/jazzy/setup.bash

# Build only the first-party packages
bash src/nav_launcher/scripts/build_nav_stack.sh

# Install Autoware CenterPoint, then build TensorRT engines
bash src/nav_launcher/scripts/install_autoware_lidar_centerpoint.sh
bash src/nav_launcher/scripts/build_centerpoint_engines.sh

# Run the stack
ros2 launch nav_launcher dummy_lidar.launch.py
ros2 launch nav_launcher ouster.launch.py

# Run package tests
colcon test --packages-select nav_launcher
colcon test-result --verbose
```

Use `--symlink-install` only on a clean build tree. CenterPoint requires a CUDA-capable GPU plus CUDA, cuDNN, and TensorRT.

## Coding Style & Naming Conventions

Python follows PEP 8 with 4-space indentation, `snake_case` functions/variables, and `PascalCase` classes. Keep lines near 100 characters and run ament flake8/pep257. C++ follows the Google-based Autoware `.clang-format` (100-column limit); run `clang-format` on touched files.

Use `snake_case` ROS package names, `<name>.launch.py` for launch files, and `snake_case.py` for node modules. Match topic and frame names in existing launch/config files.

## Testing Guidelines

`nav_launcher` uses `pytest` through `colcon`; `src/nav_launcher/test/` contains the flake8, pep257, and copyright checks. Add behavior tests as `test_<behavior>.py`. The C++ package uses `ament_lint_auto`. No coverage threshold is enforced; manually verify launch behavior and active topics.

## Commit & Pull Request Guidelines

Commit history uses short, imperative, sentence-case messages such as `Fix cv_bridge for Jazzy` and `Add traversability estimation map for costmap`. Keep commits focused; avoid Conventional Commits prefixes.

Pull requests should include a description, testing evidence, linked issues, and screenshots or RViz captures for visualization changes. State GPU/CUDA/TensorRT details when CenterPoint behavior is affected.

## Configuration Notes

The workspace path is hard-coded as `~/ouster_nav_tools_ws` in scripts and launch files; keep that location or update all references. Do not commit generated build artifacts, TensorRT engines, or ad hoc capture files; keep only intentional sample assets under `resources/`. Consult `SETUP.md` before changing launch arguments or sensor parameters.
