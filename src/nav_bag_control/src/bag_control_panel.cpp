#include "nav_bag_control/bag_control_panel.hpp"

#include <algorithm>
#include <csignal>

#include <pluginlib/class_list_macros.hpp>

#include <QComboBox>
#include <QDateTime>
#include <QtGlobal>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTextCursor>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace nav_bag_control
{

BagControlPanel::BagControlPanel(QWidget * parent)
: rviz_common::Panel(parent)
{
  QDir().mkpath(bagRoot());

  auto * main_layout = new QVBoxLayout(this);
  main_layout->setContentsMargins(10, 10, 10, 10);
  main_layout->setSpacing(8);

  auto * intro = new QLabel(
    "Record sensor data or replay a saved bag. No terminal commands are needed.", this);
  intro->setWordWrap(true);
  main_layout->addWidget(intro);

  // Recording controls.
  auto * record_box = new QGroupBox("Record a new bag", this);
  auto * record_layout = new QVBoxLayout(record_box);

  auto * preset_row = new QHBoxLayout();
  preset_row->addWidget(new QLabel("What to record:", record_box));
  preset_combo_ = new QComboBox(record_box);
  preset_combo_->addItem("Ouster point cloud only (/ouster/points)");
  preset_combo_->addItem("All topics (full system data)");
  preset_combo_->setToolTip(
    "Choose the smaller cloud-only recording, or all topics for full-system replay.");
  preset_row->addWidget(preset_combo_, 1);
  record_layout->addLayout(preset_row);

  auto * record_buttons = new QHBoxLayout();
  record_button_ = new QPushButton("Start Recording", record_box);
  record_button_->setMinimumHeight(38);
  record_button_->setStyleSheet(
    "QPushButton { background-color: #2e7d32; color: white; font-weight: bold; }");
  stop_record_button_ = new QPushButton("Stop Recording", record_box);
  stop_record_button_->setMinimumHeight(38);
  stop_record_button_->setStyleSheet(
    "QPushButton { background-color: #c62828; color: white; font-weight: bold; }");
  record_buttons->addWidget(record_button_);
  record_buttons->addWidget(stop_record_button_);
  record_layout->addLayout(record_buttons);

  record_status_ = new QLabel("Ready to record.", record_box);
  record_status_->setWordWrap(true);
  record_layout->addWidget(record_status_);

  auto * folder_row = new QHBoxLayout();
  auto * folder_label = new QLabel("Saved in: " + bagRoot(), record_box);
  folder_label->setWordWrap(true);
  folder_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
  folder_row->addWidget(folder_label, 1);
  auto * open_folder_button = new QPushButton("Open folder", record_box);
  folder_row->addWidget(open_folder_button);
  record_layout->addLayout(folder_row);

  record_log_ = new QTextEdit(record_box);
  record_log_->setReadOnly(true);
  record_log_->setMaximumHeight(70);
  record_log_->setPlaceholderText("Recording messages appear here.");
  record_layout->addWidget(record_log_);
  main_layout->addWidget(record_box);

  // Replay controls.
  auto * replay_box = new QGroupBox("Replay a saved bag", this);
  auto * replay_layout = new QVBoxLayout(replay_box);

  auto * bag_row = new QHBoxLayout();
  bag_row->addWidget(new QLabel("Bag:", replay_box));
  bag_combo_ = new QComboBox(replay_box);
  bag_combo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  bag_combo_->setMinimumContentsLength(18);
  bag_row->addWidget(bag_combo_, 1);
  refresh_button_ = new QPushButton("Refresh", replay_box);
  browse_button_ = new QPushButton("Browse...", replay_box);
  bag_row->addWidget(refresh_button_, 0);
  bag_row->addWidget(browse_button_, 0);
  replay_layout->addLayout(bag_row);

  auto * mode_row = new QHBoxLayout();
  mode_row->addWidget(new QLabel("Replay mode:", replay_box));
  replay_mode_combo_ = new QComboBox(replay_box);
  replay_mode_combo_->addItem("Play in this window (current system)");
  replay_mode_combo_->addItem("Open full-system replay (new window)");
  replay_mode_combo_->addItem("Open RViz-only replay (new window)");
  mode_row->addWidget(replay_mode_combo_, 1);
  replay_layout->addLayout(mode_row);

  auto * replay_hint = new QLabel(
    "Use this window to play into the live stack. Use a new window when you want a "
    "separate full-system or visualization-only replay.", replay_box);
  replay_hint->setWordWrap(true);
  replay_layout->addWidget(replay_hint);

  auto * replay_buttons = new QHBoxLayout();
  replay_button_ = new QPushButton("Start Replay", replay_box);
  replay_button_->setMinimumHeight(38);
  replay_button_->setStyleSheet(
    "QPushButton { background-color: #1565c0; color: white; font-weight: bold; }");
  stop_replay_button_ = new QPushButton("Stop Replay", replay_box);
  stop_replay_button_->setMinimumHeight(38);
  stop_replay_button_->setStyleSheet(
    "QPushButton { background-color: #c62828; color: white; font-weight: bold; }");
  replay_buttons->addWidget(replay_button_);
  replay_buttons->addWidget(stop_replay_button_);
  replay_layout->addLayout(replay_buttons);

  replay_status_ = new QLabel("Select a bag to replay.", replay_box);
  replay_status_->setWordWrap(true);
  replay_layout->addWidget(replay_status_);

  replay_log_ = new QTextEdit(replay_box);
  replay_log_->setReadOnly(true);
  replay_log_->setMaximumHeight(70);
  replay_log_->setPlaceholderText("Replay messages appear here.");
  replay_layout->addWidget(replay_log_);
  main_layout->addWidget(replay_box);
  main_layout->addStretch(1);

  record_process_ = new QProcess(this);
  record_process_->setProcessChannelMode(QProcess::MergedChannels);
  replay_process_ = new QProcess(this);
  replay_process_->setProcessChannelMode(QProcess::MergedChannels);

  connect(record_button_, &QPushButton::clicked, this, &BagControlPanel::startRecording);
  connect(stop_record_button_, &QPushButton::clicked, this, &BagControlPanel::stopRecording);
  connect(replay_button_, &QPushButton::clicked, this, &BagControlPanel::startReplay);
  connect(stop_replay_button_, &QPushButton::clicked, this, &BagControlPanel::stopReplay);
  connect(refresh_button_, &QPushButton::clicked, this, &BagControlPanel::refreshBagList);
  connect(browse_button_, &QPushButton::clicked, this, &BagControlPanel::browseForBag);
  connect(open_folder_button, &QPushButton::clicked, this, &BagControlPanel::openBagsFolder);

  connect(record_process_, &QProcess::readyReadStandardOutput, this, [this]() {
    appendOutput(record_process_, record_log_);
  });
  connect(
    record_process_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
    this, &BagControlPanel::onRecordFinished);
  connect(
    record_process_, &QProcess::errorOccurred, this, &BagControlPanel::onRecordError);
  connect(
    record_process_, &QProcess::stateChanged, this,
    [this](QProcess::ProcessState) {updateControls();});

  connect(replay_process_, &QProcess::readyReadStandardOutput, this, [this]() {
    appendOutput(replay_process_, replay_log_);
  });
  connect(
    replay_process_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
    this, &BagControlPanel::onReplayFinished);
  connect(
    replay_process_, &QProcess::errorOccurred, this, &BagControlPanel::onReplayError);
  connect(
    replay_process_, &QProcess::stateChanged, this,
    [this](QProcess::ProcessState) {updateControls();});

  refreshBagList();
  updateControls();
}

BagControlPanel::~BagControlPanel()
{
  // Closing RViz should still leave the active bag file in a usable state.
  if (record_process_ != nullptr && record_process_->state() != QProcess::NotRunning) {
    const qint64 pid = record_process_->processId();
    if (pid > 0) {
      ::kill(static_cast<pid_t>(pid), SIGTERM);
    }
    record_process_->waitForFinished(2000);
  }
  if (replay_process_ != nullptr && replay_process_->state() != QProcess::NotRunning) {
    const qint64 pid = replay_process_->processId();
    if (pid > 0) {
      ::kill(static_cast<pid_t>(pid), replay_is_launch_ ? SIGINT : SIGTERM);
    }
    replay_process_->waitForFinished(2000);
  }
}

void BagControlPanel::onInitialize()
{
  refreshBagList();
}

QString BagControlPanel::bagRoot() const
{
  const QString workspace_root = qEnvironmentVariable("OUSTER_NAV_TOOLS_WS_ROOT");
  if (!workspace_root.isEmpty()) {
    return QDir(workspace_root).absoluteFilePath("bags");
  }
  return QDir::home().absoluteFilePath("ouster_nav_tools_ws/bags");
}

QString BagControlPanel::selectedBagPath() const
{
  if (bag_combo_ == nullptr || bag_combo_->currentIndex() < 0) {
    return {};
  }
  return bag_combo_->currentData().toString();
}

void BagControlPanel::updateControls()
{
  const bool recording = record_process_->state() != QProcess::NotRunning;
  const bool replaying = replay_process_->state() != QProcess::NotRunning;
  const bool idle = !recording && !replaying;

  record_button_->setEnabled(idle);
  stop_record_button_->setEnabled(recording);
  preset_combo_->setEnabled(idle);

  bag_combo_->setEnabled(idle);
  replay_mode_combo_->setEnabled(idle);
  refresh_button_->setEnabled(idle);
  browse_button_->setEnabled(idle);
  replay_button_->setEnabled(idle);
  stop_replay_button_->setEnabled(replaying);
}

void BagControlPanel::setStatus(const QString & text)
{
  record_status_->setText(text);
}

void BagControlPanel::appendOutput(QProcess * process, QTextEdit * output)
{
  const QByteArray data = process->readAllStandardOutput();
  if (data.isEmpty() || output == nullptr) {
    return;
  }
  output->moveCursor(QTextCursor::End);
  output->insertPlainText(QString::fromLocal8Bit(data));
  output->moveCursor(QTextCursor::End);
}

bool BagControlPanel::startProcess(
  QProcess * process, const QStringList & args, const QString & working_dir)
{
  process->setProgram("ros2");
  process->setArguments(args);
  process->setWorkingDirectory(working_dir);
  process->start();
  if (!process->waitForStarted(3000)) {
    process->kill();
    process->waitForFinished(1000);
    return false;
  }
  return true;
}

void BagControlPanel::stopProcess(QProcess * process, int signal_number)
{
  if (process->state() == QProcess::NotRunning) {
    return;
  }

  const qint64 pid = process->processId();
  if (pid > 0) {
    ::kill(static_cast<pid_t>(pid), signal_number);
  } else {
    process->terminate();
  }

  QTimer::singleShot(4000, this, [process]() {
    if (process->state() != QProcess::NotRunning) {
      process->terminate();
    }
  });
  QTimer::singleShot(6000, this, [process]() {
    if (process->state() != QProcess::NotRunning) {
      process->kill();
    }
  });
}

void BagControlPanel::startRecording()
{
  if (record_process_->state() != QProcess::NotRunning) {
    return;
  }
  if (replay_process_->state() != QProcess::NotRunning) {
    QMessageBox::information(
      this, "Replay is running", "Stop the current replay before recording a new bag.");
    return;
  }

  const QString root = bagRoot();
  if (!QDir().mkpath(root)) {
    setStatus("Could not create the bags folder: " + root);
    return;
  }

  const QString preset = preset_combo_->currentIndex() == 0 ? "ouster_cloud" : "all_topics";
  const QString path = QDir(root).filePath(
    preset + "_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));

  QStringList args{"bag", "record", "--disable-keyboard-controls", "-o", path};
  if (preset_combo_->currentIndex() == 0) {
    args << "--topics" << "/ouster/points";
  } else {
    args << "--all-topics";
  }

  last_record_path_ = path;
  record_log_->clear();
  setStatus("Starting recording...");
  if (!startProcess(record_process_, args, root)) {
    setStatus("ROS 2 could not start. Launch RViz from a sourced ROS 2 terminal.");
    return;
  }
  setStatus("Recording to: " + path);
  updateControls();
}

void BagControlPanel::stopRecording()
{
  if (record_process_->state() == QProcess::NotRunning) {
    return;
  }
  setStatus("Finishing the bag file...");
  // ros2 bag record handles SIGTERM by closing the bag file cleanly.
  stopProcess(record_process_, SIGTERM);
}

void BagControlPanel::onRecordFinished(int exit_code, QProcess::ExitStatus exit_status)
{
  Q_UNUSED(exit_code)
  appendOutput(record_process_, record_log_);
  if (exit_status == QProcess::CrashExit) {
    setStatus("Recording stopped unexpectedly. Check the messages above.");
  } else {
    setStatus("Recording stopped. Saved in: " + last_record_path_);
  }
  refreshBagList();
  const int index = bag_combo_->findData(last_record_path_);
  if (index >= 0) {
    bag_combo_->setCurrentIndex(index);
  }
  updateControls();
}

void BagControlPanel::onRecordError(QProcess::ProcessError error)
{
  if (error == QProcess::FailedToStart) {
    setStatus("ROS 2 was not found. Launch RViz from a sourced ROS 2 terminal.");
  } else {
    setStatus("The recording process reported an error. Check the messages above.");
  }
  updateControls();
}

void BagControlPanel::refreshBagList()
{
  if (bag_combo_ == nullptr) {
    return;
  }

  const QString previous = selectedBagPath();
  QDir().mkpath(bagRoot());

  QFileInfoList entries = QDir(bagRoot()).entryInfoList(
    QDir::Dirs | QDir::NoDotAndDotDot, QDir::NoSort);
  std::sort(entries.begin(), entries.end(), [](const QFileInfo & left, const QFileInfo & right) {
    return left.lastModified() > right.lastModified();
  });

  bag_combo_->blockSignals(true);
  bag_combo_->clear();
  for (const QFileInfo & entry : entries) {
    const QString path = entry.absoluteFilePath();
    if (QFileInfo::exists(QDir(path).filePath("metadata.yaml"))) {
      bag_combo_->addItem(entry.fileName(), path);
    }
  }
  if (bag_combo_->count() == 0) {
    bag_combo_->addItem("No recordings yet", QString());
  } else if (!previous.isEmpty()) {
    const int index = bag_combo_->findData(previous);
    if (index >= 0) {
      bag_combo_->setCurrentIndex(index);
    }
  }
  bag_combo_->blockSignals(false);
  updateControls();
}

void BagControlPanel::browseForBag()
{
  const QString directory = QFileDialog::getExistingDirectory(
    this, "Choose a bag folder", bagRoot());
  if (directory.isEmpty()) {
    return;
  }
  if (!QFileInfo::exists(QDir(directory).filePath("metadata.yaml"))) {
    QMessageBox::warning(
      this, "Bag not found",
      "Choose the folder created by the recorder. It must contain a metadata.yaml file.");
    return;
  }

  if (bag_combo_->count() == 1 && bag_combo_->currentData().toString().isEmpty()) {
    bag_combo_->clear();
  }
  int index = bag_combo_->findData(directory);
  if (index < 0) {
    bag_combo_->addItem(QFileInfo(directory).fileName(), directory);
    index = bag_combo_->count() - 1;
  }
  bag_combo_->setCurrentIndex(index);
}

void BagControlPanel::openBagsFolder()
{
  QDir().mkpath(bagRoot());
  QDesktopServices::openUrl(QUrl::fromLocalFile(bagRoot()));
}

void BagControlPanel::startReplay()
{
  if (replay_process_->state() != QProcess::NotRunning) {
    return;
  }
  if (record_process_->state() != QProcess::NotRunning) {
    QMessageBox::information(
      this, "Recording is running", "Stop the current recording before replaying a bag.");
    return;
  }

  const QString path = selectedBagPath();
  if (path.isEmpty()) {
    QMessageBox::information(
      this, "No bag selected", "Record a bag first, or use Browse to choose a bag folder.");
    return;
  }

  const int mode = replay_mode_combo_->currentIndex();
  QStringList args;
  replay_is_launch_ = mode != 0;
  if (mode == 0) {
    args = QStringList{"bag", "play", "--disable-keyboard-controls", path};
  } else {
    const QString mode_name = mode == 1 ? "full" : "visualize";
    args = QStringList{
      "launch", "nav_launcher", "replay.launch.py",
      "bag_path:=" + path, "mode:=" + mode_name};
  }

  replay_log_->clear();
  replay_status_->setText(mode == 0 ? "Playing bag in this window..." : "Opening replay window...");
  if (!startProcess(replay_process_, args, bagRoot())) {
    replay_status_->setText("ROS 2 could not start. Launch RViz from a sourced ROS 2 terminal.");
    return;
  }
  updateControls();
}

void BagControlPanel::stopReplay()
{
  if (replay_process_->state() == QProcess::NotRunning) {
    return;
  }
  replay_status_->setText("Stopping replay...");
  // Bag playback closes cleanly on SIGTERM; ros2 launch shuts children down on SIGINT.
  stopProcess(replay_process_, replay_is_launch_ ? SIGINT : SIGTERM);
}

void BagControlPanel::onReplayFinished(int exit_code, QProcess::ExitStatus exit_status)
{
  Q_UNUSED(exit_code)
  appendOutput(replay_process_, replay_log_);
  if (exit_status == QProcess::CrashExit) {
    replay_status_->setText("Replay stopped unexpectedly. Check the messages above.");
  } else {
    replay_status_->setText("Replay finished.");
  }
  updateControls();
}

void BagControlPanel::onReplayError(QProcess::ProcessError error)
{
  if (error == QProcess::FailedToStart) {
    replay_status_->setText("ROS 2 was not found. Launch RViz from a sourced ROS 2 terminal.");
  } else {
    replay_status_->setText("The replay process reported an error. Check the messages above.");
  }
  updateControls();
}

}  // namespace nav_bag_control

PLUGINLIB_EXPORT_CLASS(nav_bag_control::BagControlPanel, rviz_common::Panel)
