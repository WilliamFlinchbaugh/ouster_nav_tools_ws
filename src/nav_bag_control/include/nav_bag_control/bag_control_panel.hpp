#ifndef NAV_BAG_CONTROL__BAG_CONTROL_PANEL_HPP_
#define NAV_BAG_CONTROL__BAG_CONTROL_PANEL_HPP_

#include <QProcess>
#include <QString>

#include "rviz_common/panel.hpp"

class QComboBox;
class QLabel;
class QPushButton;
class QTextEdit;

namespace nav_bag_control
{

class BagControlPanel : public rviz_common::Panel
{
  Q_OBJECT

public:
  explicit BagControlPanel(QWidget * parent = nullptr);
  ~BagControlPanel() override;

  void onInitialize() override;

private Q_SLOTS:
  void startRecording();
  void stopRecording();
  void onRecordFinished(int exit_code, QProcess::ExitStatus exit_status);
  void onRecordError(QProcess::ProcessError error);
  void startReplay();
  void stopReplay();
  void onReplayFinished(int exit_code, QProcess::ExitStatus exit_status);
  void onReplayError(QProcess::ProcessError error);
  void browseForBag();
  void refreshBagList();
  void openBagsFolder();

private:
  QString bagRoot() const;
  QString selectedBagPath() const;
  void updateControls();
  void setStatus(const QString & text);
  void appendOutput(QProcess * process, QTextEdit * output);
  bool startProcess(QProcess * process, const QStringList & args, const QString & working_dir);
  void stopProcess(QProcess * process, int signal_number);

  QComboBox * preset_combo_;
  QPushButton * record_button_;
  QPushButton * stop_record_button_;
  QLabel * record_status_;

  QComboBox * bag_combo_;
  QComboBox * replay_mode_combo_;
  QPushButton * refresh_button_;
  QPushButton * browse_button_;
  QPushButton * replay_button_;
  QPushButton * stop_replay_button_;
  QLabel * replay_status_;

  QTextEdit * record_log_;
  QTextEdit * replay_log_;

  QProcess * record_process_;
  QProcess * replay_process_;
  bool replay_is_launch_{false};
  QString last_record_path_;
};

}  // namespace nav_bag_control

#endif  // NAV_BAG_CONTROL__BAG_CONTROL_PANEL_HPP_
