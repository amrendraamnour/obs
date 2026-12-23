#pragma once

#include <QColor>
#include <QDialog>

class QCheckBox;
class QLabel;
class QPushButton;
class QSlider;

struct EcammThemeSettings {
	bool enabled = false;
	QColor bgColor = QColor("#18191e");
	QColor highlightColor = QColor("#3b82f6");
	QColor activeColor = QColor("#2563eb");
	QColor inactiveColor = QColor("#2a2c34");
	int opacity = 100;
	int cornerRadius = 10;

	static EcammThemeSettings Load();
	void Save() const;
};

class OBSThemeCustomizer : public QDialog {
	Q_OBJECT

public:
	explicit OBSThemeCustomizer(QWidget *parent = nullptr);

private slots:
	void PickColor(QColor &target, QPushButton *btn);
	void OnChanged();
	void OnReset();

private:
	void SyncUI();
	void UpdateColorButton(QPushButton *btn, const QColor &color);

	EcammThemeSettings settings;

	QCheckBox *enableCheck = nullptr;
	QPushButton *bgBtn = nullptr;
	QPushButton *highlightBtn = nullptr;
	QPushButton *activeBtn = nullptr;
	QPushButton *inactiveBtn = nullptr;
	QSlider *opacitySlider = nullptr;
	QLabel *opacityLabel = nullptr;
	QSlider *radiusSlider = nullptr;
	QLabel *radiusLabel = nullptr;
};
