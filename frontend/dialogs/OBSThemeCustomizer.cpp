#include "OBSThemeCustomizer.hpp"

#include <OBSApp.hpp>
#include <widgets/OBSBasic.hpp>

#include <QCheckBox>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include "moc_OBSThemeCustomizer.cpp"

EcammThemeSettings EcammThemeSettings::Load()
{
	EcammThemeSettings s;
	config_t *cfg = App()->GetUserConfig();
	if (!cfg) {
		return s;
	}

	s.enabled = config_get_bool(cfg, "EcammTheme", "Enabled");
	if (const char *v = config_get_string(cfg, "EcammTheme", "BgColor")) {
		QColor c(v);
		if (c.isValid())
			s.bgColor = c;
	}
	if (const char *v = config_get_string(cfg, "EcammTheme", "HighlightColor")) {
		QColor c(v);
		if (c.isValid())
			s.highlightColor = c;
	}
	if (const char *v = config_get_string(cfg, "EcammTheme", "ActiveColor")) {
		QColor c(v);
		if (c.isValid())
			s.activeColor = c;
	}
	if (const char *v = config_get_string(cfg, "EcammTheme", "InactiveColor")) {
		QColor c(v);
		if (c.isValid())
			s.inactiveColor = c;
	}
	if (config_has_user_value(cfg, "EcammTheme", "Opacity")) {
		s.opacity = std::clamp(int(config_get_int(cfg, "EcammTheme", "Opacity")), 40, 100);
	}
	if (config_has_user_value(cfg, "EcammTheme", "CornerRadius")) {
		s.cornerRadius = std::clamp(int(config_get_int(cfg, "EcammTheme", "CornerRadius")), 0, 24);
	}
	return s;
}

void EcammThemeSettings::Save() const
{
	config_t *cfg = App()->GetUserConfig();
	if (!cfg) {
		return;
	}

	config_set_bool(cfg, "EcammTheme", "Enabled", enabled);
	config_set_string(cfg, "EcammTheme", "BgColor", bgColor.name(QColor::HexRgb).toUtf8().constData());
	config_set_string(cfg, "EcammTheme", "HighlightColor", highlightColor.name(QColor::HexRgb).toUtf8().constData());
	config_set_string(cfg, "EcammTheme", "ActiveColor", activeColor.name(QColor::HexRgb).toUtf8().constData());
	config_set_string(cfg, "EcammTheme", "InactiveColor", inactiveColor.name(QColor::HexRgb).toUtf8().constData());
	config_set_int(cfg, "EcammTheme", "Opacity", opacity);
	config_set_int(cfg, "EcammTheme", "CornerRadius", cornerRadius);
	config_save_safe(cfg, "tmp", nullptr);
}

OBSThemeCustomizer::OBSThemeCustomizer(QWidget *parent) : QDialog(parent)
{
	setWindowTitle(tr("Customize Theme"));
	setMinimumWidth(360);

	settings = EcammThemeSettings::Load();

	QVBoxLayout *root = new QVBoxLayout(this);

	enableCheck = new QCheckBox(tr("Enable Custom Theme"), this);
	connect(enableCheck, &QCheckBox::toggled, this, [this](bool checked) {
		settings.enabled = checked;
		OnChanged();
	});
	root->addWidget(enableCheck);

	QFormLayout *form = new QFormLayout();

	bgBtn = new QPushButton(this);
	highlightBtn = new QPushButton(this);
	activeBtn = new QPushButton(this);
	inactiveBtn = new QPushButton(this);

	connect(bgBtn, &QPushButton::clicked, this, [this]() { PickColor(settings.bgColor, bgBtn); });
	connect(highlightBtn, &QPushButton::clicked, this, [this]() { PickColor(settings.highlightColor, highlightBtn); });
	connect(activeBtn, &QPushButton::clicked, this, [this]() { PickColor(settings.activeColor, activeBtn); });
	connect(inactiveBtn, &QPushButton::clicked, this, [this]() { PickColor(settings.inactiveColor, inactiveBtn); });

	form->addRow(tr("Background Color"), bgBtn);
	form->addRow(tr("Highlight Color"), highlightBtn);
	form->addRow(tr("Active Color"), activeBtn);
	form->addRow(tr("Inactive Color"), inactiveBtn);

	QHBoxLayout *opacityRow = new QHBoxLayout();
	opacitySlider = new QSlider(Qt::Horizontal, this);
	opacitySlider->setRange(40, 100);
	opacityLabel = new QLabel(this);
	opacityRow->addWidget(opacitySlider, 1);
	opacityRow->addWidget(opacityLabel);
	connect(opacitySlider, &QSlider::valueChanged, this, [this](int val) {
		settings.opacity = val;
		opacityLabel->setText(QString::number(val) + "%");
		OnChanged();
	});
	form->addRow(tr("Opacity"), opacityRow);

	QHBoxLayout *radiusRow = new QHBoxLayout();
	radiusSlider = new QSlider(Qt::Horizontal, this);
	radiusSlider->setRange(0, 24);
	radiusLabel = new QLabel(this);
	radiusRow->addWidget(radiusSlider, 1);
	radiusRow->addWidget(radiusLabel);
	connect(radiusSlider, &QSlider::valueChanged, this, [this](int val) {
		settings.cornerRadius = val;
		radiusLabel->setText(QString::number(val) + "px");
		OnChanged();
	});
	form->addRow(tr("Corner Radius"), radiusRow);

	root->addLayout(form);

	QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close | QDialogButtonBox::RestoreDefaults, this);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
	connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this,
		&OBSThemeCustomizer::OnReset);
	root->addWidget(buttons);

	SyncUI();
}

void OBSThemeCustomizer::UpdateColorButton(QPushButton *btn, const QColor &color)
{
	btn->setText(color.name(QColor::HexRgb).toUpper());
	btn->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid #555; padding: 4px 10px;")
				   .arg(color.name(QColor::HexRgb))
				   .arg(color.lightness() > 140 ? "#111111" : "#ffffff"));
}

void OBSThemeCustomizer::SyncUI()
{
	QSignalBlocker b1(enableCheck);
	QSignalBlocker b2(opacitySlider);
	QSignalBlocker b3(radiusSlider);

	enableCheck->setChecked(settings.enabled);
	UpdateColorButton(bgBtn, settings.bgColor);
	UpdateColorButton(highlightBtn, settings.highlightColor);
	UpdateColorButton(activeBtn, settings.activeColor);
	UpdateColorButton(inactiveBtn, settings.inactiveColor);
	opacitySlider->setValue(settings.opacity);
	opacityLabel->setText(QString::number(settings.opacity) + "%");
	radiusSlider->setValue(settings.cornerRadius);
	radiusLabel->setText(QString::number(settings.cornerRadius) + "px");
}

void OBSThemeCustomizer::PickColor(QColor &target, QPushButton *btn)
{
	QColor chosen = QColorDialog::getColor(target, this, tr("Select Color"));
	if (!chosen.isValid()) {
		return;
	}
	target = chosen;
	settings.enabled = true;
	enableCheck->setChecked(true);
	UpdateColorButton(btn, target);
	OnChanged();
}

void OBSThemeCustomizer::OnChanged()
{
	settings.Save();
	if (OBSBasic *main = OBSBasic::Get()) {
		main->ApplyEcammTheme();
	}
}

void OBSThemeCustomizer::OnReset()
{
	settings = EcammThemeSettings();
	settings.Save();
	SyncUI();
	if (OBSBasic *main = OBSBasic::Get()) {
		main->ApplyEcammTheme();
	}
}
