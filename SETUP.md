# ouster_nav_tools_ws full setup guide

This guide explains how to set up the Ouster + Nav2 + CenterPoint visualization
stack on a fresh Ubuntu/ROS 2 Jazzy host. It is written to be copied to another
computer as-is.

## 1. What this stack does

The setup covers:

- A dummy or real Ouster point cloud publisher
- A Nav2 / traversability stack for context
- Autoware `autoware_lidar_centerpoint` for object detection
- A small marker converter that publishes detection boxes to RViz

The important topics are:

- `/ouster/points` — original dummy/Ouster point cloud
- `/ouster/points_filtered_raw` — cropbox-filtered raw layout
- `/ouster/points_filtered` — cropbox-filtered `PointXYZIRC` used by CenterPoint
- `/perception/object_recognition/detection/objects` — Autoware detection output
- `/perception/detection_markers` — RViz-friendly marker array

The dummy/Ouster publisher outputs a wider point layout than the CenterPoint model
wants. The pipeline applies the cropbox first, then converts the filtered cloud to
Autoware `PointXYZIRC` before CenterPoint. If you use another point layout, you may
need to extend the converter.

## 2. Prerequisites

You will need:

- Ubuntu 24.04 (native or WSL2)
- Internet access for cloning the workspace, its submodules, Autoware, and rosdep deps
- Git access to `https://github.com/WilliamFlinchbaugh/ouster_nav_tools_ws.git`
- ROS 2 Jazzy
- Git, colcon, rosdep, rviz2
- A CUDA-capable GPU and working NVIDIA driver if you want CenterPoint
- CUDA + cuDNN + **TensorRT** if you want CenterPoint

`nvidia-smi` only confirms GPU/driver access. It does **not** prove TensorRT is
installed.

If you do not want object detection at all, skip the GPU, TensorRT, and engine
build steps and use `use_centerpoint:=false` when launching the stack.

If you are using WSL2, install the NVIDIA Windows driver on the Windows host and
enable WSL support. `nvidia-smi` should then be available inside WSL2.
If `nvidia-smi` is missing, install the NVIDIA driver first.

## 3. Fresh host tooling

If ROS 2 is not installed, add the ROS 2 apt source first, following the
official Jazzy instructions:

```bash
sudo apt update
sudo apt install -y software-properties-common curl
sudo add-apt-repository universe -y
export ROS_APT_SOURCE_VERSION=$(curl -s \
  https://api.github.com/repos/ros-infrastructure/ros-apt-source/releases/latest \
  | grep -F "tag_name" | awk -F\" '{print $4}')
curl -L -o /tmp/ros2-apt-source.deb \
  "https://github.com/ros-infrastructure/ros-apt-source/releases/download/${ROS_APT_SOURCE_VERSION}/ros2-apt-source_${ROS_APT_SOURCE_VERSION}.$(. /etc/os-release && echo $VERSION_CODENAME)_all.deb"
sudo dpkg -i /tmp/ros2-apt-source.deb
sudo apt update
```

Then install ROS 2 and the base tools:

```bash
sudo apt install -y ros-jazzy-desktop
sudo apt install -y \
  build-essential \
  cmake \
  git \
  curl \
  python3-pip \
  python3-rosdep \
  python3-colcon-common-extensions \
  python3-vcstool \
  python3-numpy \
  qtbase5-dev
```

`ros-jazzy-desktop` includes `rviz2`; do not try to install a package named
`rviz2`.

If ROS 2 is already installed, just source it:

```bash
source /opt/ros/jazzy/setup.bash
```

If `rosdep` has never been initialized, run:

```bash
sudo rosdep init
rosdep update
```

## 4. Workspace layout and model files

The commands below assume `~/ouster_nav_tools_ws`. The scripts and launch defaults use
`${OUSTER_NAV_TOOLS_WS_ROOT:-$HOME/ouster_nav_tools_ws}`; set `OUSTER_NAV_TOOLS_WS_ROOT` if you relocate
the workspace, and replace `~/ouster_nav_tools_ws` in the shell commands below.

A useful workspace layout looks like:

```text
~/ouster_nav_tools_ws
├── .gitignore
├── .gitmodules
├── README.md
├── SETUP.md
├── update.sh
├── resources/
│   ├── centerpoint/
│   │   ├── pts_voxel_encoder.onnx
│   │   ├── pts_backbone_neck_head.onnx
│   │   ├── ml_package.param.yaml
│   │   └── detection_class_remapper.param.yaml
│   └── frame_000016.pcd   # sample cloud for dummy mode
├── src/
│   ├── nav_launcher/
│   ├── nav_bag_control/
│   └── Traversability/
└── bags/              # created automatically for recordings
```

The shared repository already includes the ONNX models and parameter files under
`resources/centerpoint`, plus the sample PCD used by dummy mode. If you use a
custom model bundle, copy it into the same folder:

```bash
mkdir -p ~/ouster_nav_tools_ws/resources/centerpoint
cp -r /path/to/centerpoint/* ~/ouster_nav_tools_ws/resources/centerpoint/
```

The setup creates two engine files automatically beside the ONNX files:

```text
pts_voxel_encoder.engine
pts_backbone_neck_head.engine
```

## 5. Get the workspace

The workspace is distributed as one repository. `src/nav_launcher` and
`src/Traversability` are Git submodules; `src/nav_bag_control`, `SETUP.md`,
`README.md`, and `resources/` are tracked directly in the root repository.

### Option A: clone the repository (recommended)

```bash
git clone --recurse-submodules --jobs 4 \
  https://github.com/WilliamFlinchbaugh/ouster_nav_tools_ws.git \
  ~/ouster_nav_tools_ws
cd ~/ouster_nav_tools_ws
```

If the repository was cloned without submodules, initialize them:

```bash
git submodule update --init --recursive
```

Pull future updates and pinned submodule revisions with:

```bash
cd ~/ouster_nav_tools_ws
./update.sh
```

`update.sh` does not update the installer-managed Autoware tree. Re-run the
CenterPoint installer when you intentionally want a new Autoware revision.

### Option B: transfer a working checkout

Use this only when the target machine cannot clone the repository. From a
working checkout, create a transfer archive:

```bash
cd ~/ouster_nav_tools_ws
tar czf ouster_nav_tools_ws_src.tar.gz \
  --exclude='*/build' --exclude='*/build/*' \
  --exclude='*/install' --exclude='*/install/*' \
  --exclude='*/log' --exclude='*/log/*' \
  --exclude='*/.git' --exclude='*/.git/*' \
  --exclude='*/__pycache__' --exclude='*/__pycache__/*' \
  --exclude='*.engine' \
  SETUP.md README.md AGENTS.md update.sh \
  src/nav_launcher \
  src/nav_bag_control \
  src/Traversability \
  resources/centerpoint \
  resources/frame_000016.pcd
```

Then on the new machine, extract it and make the helper scripts executable:

```bash
cd ~/ouster_nav_tools_ws
tar xzf /path/to/ouster_nav_tools_ws_src.tar.gz
chmod +x src/nav_launcher/scripts/*.sh update.sh
```

The ONNX models and their parameter files are included in `resources/centerpoint`.
The generated `.engine` files are intentionally excluded and must be rebuilt on
the target machine.

You normally do **not** need to copy `src/autoware`; the CenterPoint installer
will clone and import it. If you copy an existing `src/autoware`, include its
`.git` directory; the installer only reuses a checkout it recognizes as a Git
repository, and cloning into a non-empty directory without `.git` fails.

If you copy files another way and include `build/`, `install/`, or `log/`,
delete them on the new machine before rebuilding.
If you copy files through Windows, remember that shell scripts need Unix line
endings. If you see `bad interpreter` errors, run:

```bash
sed -i 's/\r$//' src/nav_launcher/scripts/*.sh update.sh
```


## 5.1 Install ROS package dependencies

After cloning or copying the workspace, install the package dependencies:

```bash
source /opt/ros/jazzy/setup.bash
cd "${OUSTER_NAV_TOOLS_WS_ROOT:-$HOME/ouster_nav_tools_ws}"
rosdep install --rosdistro jazzy \
  --from-paths src/nav_launcher src/nav_bag_control src/Traversability \
  --ignore-src --skip-keys autoware_lidar_centerpoint -r -y
```

This installs Nav2, `pcl_ros`, `ouster_ros`, the grid-map packages, the RViz
plugins used by the checked-in configs, and the other ROS dependencies declared
by the first-party packages. `autoware_lidar_centerpoint` is skipped because it
is built from source in Section 7; CenterPoint is optional.

If you already ran the CenterPoint installer, its own `rosdep` step covers these
too, but running this command is safe and makes the no-CenterPoint path work.

## 6. Install CUDA + TensorRT

Check whether the GPU stack is usable:

```bash
nvidia-smi
nvcc --version
ldconfig -p | grep -E 'libnvinfer|libcudnn'
find /usr/local /usr/lib /opt -name 'NvInfer.h' 2>/dev/null | head
```

The Python `tensorrt` module is optional. A failure of
`python3 -c 'import tensorrt'` does not by itself mean the C++ TensorRT
libraries are missing.

If TensorRT is missing, the easiest supported path is to use the Autoware
Ansible setup:

```bash
cd ~/ouster_nav_tools_ws
if [[ ! -d src/autoware/.git ]]; then
  mkdir -p src/autoware
  git clone --depth 1 --single-branch \
    https://github.com/autowarefoundation/autoware.git src/autoware
fi

cd src/autoware
bash ansible/scripts/install-ansible.sh

# install-ansible.sh installs pipx applications in ~/.local/bin. Make them
# visible in this shell before running the next two commands, or open a new
# terminal.
export PATH="${PIPX_BIN_DIR:-$HOME/.local/bin}:$PATH"

ansible-galaxy collection install -f -r ansible-galaxy-requirements.yaml

# Install the GPU-related stack. Omit --ask-become-pass only if sudo is
# passwordless.
ansible-playbook autoware.dev_env.install_dev_env --tags nvidia --ask-become-pass
```

This is the safe route because it installs the CUDA/TensorRT combination expected
by Autoware. Pip-only TensorRT packages are often not enough for the C++ build.

On WSL, set the Linux CUDA toolkit root before building if CMake picks the Windows-side toolkit:

```bash
export CUDA_TOOLKIT_ROOT=/usr/local/cuda-13.0
export CUDAToolkit_ROOT=$CUDA_TOOLKIT_ROOT
export CUDACXX=$CUDA_TOOLKIT_ROOT/bin/nvcc
export PATH=$CUDA_TOOLKIT_ROOT/bin:$PATH
```

## 7. Install the CenterPoint package

This helper script is used on a fresh machine before the full workspace build. It
knows how to fetch the Autoware packages required by the CenterPoint node. It
expects CUDA/TensorRT; the model files are needed later when building engines.

Run the helper script from the workspace root:

```bash
cd ~/ouster_nav_tools_ws
bash src/nav_launcher/scripts/install_autoware_lidar_centerpoint.sh
```

It will:

1. Check whether TensorRT can be found.
2. Clone the Autoware meta workspace if it is not already present.
3. Import the Autoware repositories.
4. Install the required dependencies with rosdep.
5. Build only `autoware_lidar_centerpoint` and its dependencies.
6. Leave the rest of the workspace for you to build separately.

It does **not** install the NVIDIA driver, CUDA, or TensorRT on its own.

If you know TensorRT is installed but the check still fails, run:

```bash
bash src/nav_launcher/scripts/install_autoware_lidar_centerpoint.sh --skip-tensorrt-check
```

Only use that if you are certain TensorRT is present; otherwise the build may
still fail later.

After the install finishes, verify the package is visible:

```bash
source /opt/ros/jazzy/setup.bash
source ~/ouster_nav_tools_ws/install/setup.bash
ros2 pkg list | grep -q '^autoware_lidar_centerpoint$'
```

If that command succeeds, the CenterPoint package is available to ROS 2.

## 8. Build only the packages you need

Do **not** build the whole Autoware workspace for this demo. The CenterPoint
installer already builds `autoware_lidar_centerpoint` and its dependencies.
For the visualization stack, build only `nav_launcher`,
`nav_bag_control`, and `traversability_gridmap`:

```bash
cd ~/ouster_nav_tools_ws
bash src/nav_launcher/scripts/build_nav_stack.sh
```

This uses:

```bash
colcon build --packages-select nav_launcher nav_bag_control traversability_gridmap
```

and stays to roughly the small set of packages you actually launch, not the full
Autoware universe.

If you skipped CenterPoint, that is fine; Section 5.1 installed the nav-stack
dependencies. Launch with `use_centerpoint:=false`.

If you intentionally want symlinked launch files, use:

```bash
bash src/nav_launcher/scripts/build_nav_stack.sh --symlink-install
```

The script cleans only the `nav_launcher`, `nav_bag_control`, and
`traversability_gridmap` build/install directories, so the CenterPoint install
is preserved. If a previous mixed build still causes:

```text
failed to create symbolic link ... because existing path cannot be removed
```

remove those three packages' `build/` and `install/` directories and rebuild.
Do not delete the whole workspace `install/` directory unless you intend to
rebuild the Autoware packages too.

## 9. Build detection engines

Remove any engine files copied from another machine, then build the TensorRT
engines from the ONNX files:

```bash
cd "${OUSTER_NAV_TOOLS_WS_ROOT:-$HOME/ouster_nav_tools_ws}"
rm -f "${OUSTER_NAV_TOOLS_WS_ROOT:-$HOME/ouster_nav_tools_ws}"/resources/centerpoint/*.engine
bash src/nav_launcher/scripts/build_centerpoint_engines.sh
```

The build script reuses a valid existing engine file, so deleting old `.engine`
files is how you force a clean rebuild for this GPU/driver/TensorRT combination.

Engine files are tied to the GPU, driver, CUDA, and TensorRT versions. If you copy
a workspace between different machines, it is safer to rebuild the engines rather than
copy them.


If you are using a different model directory, delete its engine files and pass
the path manually:

```bash
rm -f /path/to/model/*.engine
bash src/nav_launcher/scripts/build_centerpoint_engines.sh /path/to/model
```

You do not need the engine files if you disable CenterPoint, but you do need them
to produce actual object detections.

## 10. Run the stack

Source the environment before launching:

```bash
source /opt/ros/jazzy/setup.bash
source ~/ouster_nav_tools_ws/install/setup.bash
```

For the dummy lidar replay (the default PCD is
`$HOME/ouster_nav_tools_ws/resources/frame_000016.pcd`):

```bash
ros2 launch nav_launcher dummy_lidar.launch.py
```

The sample PCD is included in the repository; `pcd_path` overrides it.

Or point it at a specific PCD file:

```bash
ros2 launch nav_launcher dummy_lidar.launch.py pcd_path:=/path/to/cloud.pcd
```

For the real Ouster sensor, first check `~/ouster_nav_tools_ws/src/nav_launcher/config/driver_params.yaml`
and update the sensor hostname / UDP settings if needed. Then run:

```bash
ros2 launch nav_launcher ouster.launch.py
```

If you want to disable CenterPoint on a low-power machine, this also disables the
RViz marker converter:

```bash
ros2 launch nav_launcher dummy_lidar.launch.py use_centerpoint:=false
```

If you want to override the detection model path:

```bash
ros2 launch nav_launcher dummy_lidar.launch.py model_path:=/path/to/resources/centerpoint
```

## 10.1 Record and replay from RViz

The RViz configuration includes a **Bag Control** panel for non-programmer use.
Recordings are saved under `${OUSTER_NAV_TOOLS_WS_ROOT:-$HOME/ouster_nav_tools_ws}/bags/`.

- **Ouster point cloud only** records `/ouster/points`.
- **All topics** records every non-hidden topic for full-system replay.
- **Start Recording** / **Stop Recording** manage the ROS 2 bag process.
- **Play in this window** plays a selected bag into the currently running system.
- **Open full-system replay** starts Nav2, traversability, CenterPoint, RViz, and playback.
- **Open RViz-only replay** starts RViz, static TF publishers, and playback
  without the processing nodes.

**Play in this window** uses the current stack's clock settings. Use it with a
live wall-time stack (dummy, Ouster, or PCAP). For a replay stack started with
`use_sim_time:=true`, use one of the new-window replay options so `/clock` is
played.

The equivalent terminal commands remain available:

```bash
ros2 bag record -o ~/ouster_nav_tools_ws/bags/my_bag --topics /ouster/points
ros2 bag record --all-topics -o ~/ouster_nav_tools_ws/bags/my_full_bag
ros2 bag play ~/ouster_nav_tools_ws/bags/my_bag
ros2 launch nav_launcher replay.launch.py bag_path:=$HOME/ouster_nav_tools_ws/bags/my_bag mode:=visualize
ros2 launch nav_launcher replay.launch.py bag_path:=$HOME/ouster_nav_tools_ws/bags/my_full_bag mode:=full
```

## 10.2 Replay an Ouster PCAP

Use the dedicated PCAP launch to publish a recorded Ouster capture through the
same stack as the live sensor:

```bash
source /opt/ros/jazzy/setup.bash
source ~/ouster_nav_tools_ws/install/setup.bash

ros2 launch nav_launcher pcap.launch.py \
  pcap_path:=/path/to/recording.pcap \
  metadata_path:=/path/to/metadata.json
```

`metadata_path` can be omitted when the metadata file is named like the PCAP:
`recording.json` beside `recording.pcap`.

The launch uses `ouster_ros/replay_pcap.launch.xml` and passes
`point_type:=xyzir`, `viz:=false`, and `use_system_default_qos:=true`, then
starts the normal nav_launcher RViz/Nav2/traversability/CenterPoint stack.

PCAP replay requires the `os_pcap` executable. Some packaged `ouster_ros`
builds omit it. If the launch reports that `os_pcap` is missing, rebuild
`ouster_ros` from source with PCAP support:

```bash
sudo apt install -y libpcap-dev libtins-dev

mkdir -p ~/ouster_nav_tools_ws/src/ouster_ros_src
git clone -b ros2 --recurse-submodules \
  https://github.com/ouster-lidar/ouster-ros.git \
  ~/ouster_nav_tools_ws/src/ouster_ros_src
cd ~/ouster_nav_tools_ws
colcon build --packages-up-to ouster_ros --cmake-args -DBUILD_PCAP=ON
source install/setup.bash
ros2 pkg executables ouster_ros | grep os_pcap
```

## 11. RViz / detected objects

Use RViz to inspect the output. The `MarkerArray` display in the checked-in config
listens to:

```text
/perception/detection_markers
```

You can also verify the upstream detections with:

```bash
ros2 topic echo --once /perception/object_recognition/detection/objects
```

To see what topics are actually active:

```bash
ros2 topic list
```

If you need to run the marker converter by itself:

```bash
ros2 run nav_launcher detected_objects_markers
```

## 12. Useful launch overrides

All launch files accept the same optional CenterPoint arguments:

```bash
ros2 launch nav_launcher dummy_lidar.launch.py \
  use_centerpoint:=true \
  pointcloud_topic:=/ouster/points_filtered \
  detections_topic:=/perception/object_recognition/detection/objects \
  model_path:=/path/to/resources/centerpoint \
  build_only:=false
```

The important ones are:

- `use_centerpoint` — enable CenterPoint
- `pointcloud_topic` — point cloud input
- `detections_topic` — Autoware detection output
- `model_path` — centerpoint model folder
- `build_only` — build engines in the CenterPoint node and shut that node down;
  other nodes continue. Prefer `build_centerpoint_engines.sh` for a clean build.

## 13. Troubleshooting

### `nvidia-smi` works but CenterPoint does not

That usually means CUDA/TensorRT is missing. Check:

```bash
nvcc --version
ldconfig -p | grep -E 'libnvinfer|libcudnn'
```

If either returns nothing, install CUDA/cuDNN/TensorRT using the Autoware Ansible
setup, then rebuild the engines.

### `autoware_lidar_centerpoint was not found`

This means the Autoware package is not built or sourced. Re-run:

```bash
cd ~/ouster_nav_tools_ws
bash src/nav_launcher/scripts/install_autoware_lidar_centerpoint.sh
source /opt/ros/jazzy/setup.bash
source install/setup.bash
```

### The launch says CenterPoint is disabled due to missing model files

Check that all model-bundle files exist:

```bash
ls -l ~/ouster_nav_tools_ws/resources/centerpoint/pts_voxel_encoder.onnx \
      ~/ouster_nav_tools_ws/resources/centerpoint/pts_backbone_neck_head.onnx \
      ~/ouster_nav_tools_ws/resources/centerpoint/ml_package.param.yaml \
      ~/ouster_nav_tools_ws/resources/centerpoint/detection_class_remapper.param.yaml
```

If any are missing, copy the complete bundle into that folder or pass
`model_path:=...` to the launch.

### CenterPoint fails to infer

- Verify `nvidia-smi` works.
- Verify TensorRT headers and libraries are installed.
- Rebuild the engine files.
- If using a different machine, rebuild `.engine` files rather than copying them.

### detections are empty

Check the topic:

```bash
ros2 topic echo --once /perception/object_recognition/detection/objects
```

If it exists but is empty, the model ran but found no objects. If it does not
exist, CenterPoint was probably not launched or TensorRT is not working.

### PCDs do not produce detections

Some dummy PCD files only include `x, y, z`, or `x, y, z, intensity, reflectivity`.
CenterPoint commonly expects a point type with at least `x, y, z, intensity`.
The converter requires an `intensity` field; a cloud with only `x, y, z` or
only `reflectivity` is skipped.

The XYZIRC converter maps intensity to Autoware's 8-bit field. It prefers
Ouster `reflectivity` when present; otherwise it auto-scales `intensity` once
per recording. `intensity_source` and `intensity_scale` are node parameters, not
launch arguments. Set them on the running converter with:

```bash
ros2 param set /pointcloud_xyzirc_converter intensity_source intensity
ros2 param set /pointcloud_xyzirc_converter intensity_scale 0.25
```

or add them to the converter node parameters in the launch file.

## 14. Quick checklist for moving to another machine

- Clone the workspace repository with submodules:
  - `git clone --recurse-submodules https://github.com/WilliamFlinchbaugh/ouster_nav_tools_ws.git`
- If the repository was already cloned, initialize submodules:
  - `git submodule update --init --recursive`
- Pull later updates with:
  - `./update.sh`
- Model files:
  - `resources/centerpoint` is included in the repository
  - `resources/frame_000016.pcd` is included for dummy mode
- Helper scripts:
  - `src/nav_launcher/scripts/*.sh`
  - `update.sh`
- ROS dependencies:
  - run the `rosdep install` command from Section 5.1
- PCAP rebuild materials, only if needed:
  - `src/ouster_ros_src`
- Do not copy `build/`, `install/`, `log/`, `.git`, or `__pycache__/`
- Do not copy `.engine` files; rebuild them on the new machine
- Make scripts executable if you copy them manually
- Use `use_centerpoint:=false` if the new machine has no GPU or no TensorRT

