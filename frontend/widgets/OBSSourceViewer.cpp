#include "OBSSourceViewer.hpp"

#include "OBSBasic.hpp"
#include "OBSProjector.hpp"
#include "OBSQTDisplay.hpp"

#include <components/Multiview.hpp>
#include <utility/display-helpers.hpp>
#include <qt-wrappers.hpp>

#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "moc_OBSSourceViewer.cpp"

OBSSourceViewer::OBSSourceViewer(QWidget *parent) : QWidget(parent)
{
	setObjectName(QStringLiteral("sourceViewerWidget"));

	QVBoxLayout *rootLayout = new QVBoxLayout(this);
	rootLayout->setContentsMargins(0, 0, 0, 0);
	rootLayout->setSpacing(0);

	/* Compact Ecamm-style source header bar */
	QWidget *header = new QWidget(this);
	header->setObjectName(QStringLiteral("sourceViewerHeader"));
	QHBoxLayout *headerLayout = new QHBoxLayout(header);
	headerLayout->setContentsMargins(8, 4, 8, 4);
	headerLayout->setSpacing(6);

	titleLabel = new QLabel(QTStr("Basic.Main.Sources"), header);
	titleLabel->setObjectName(QStringLiteral("sourceViewerTitle"));
	titleLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

	pinButton = new QPushButton(tr("Pin"), header);
	pinButton->setObjectName(QStringLiteral("sourceViewerPinButton"));
	pinButton->setCheckable(true);
	pinButton->setChecked(false);
	pinButton->setToolTip(tr("Keep displaying this source even when selecting another source"));
	connect(pinButton, &QPushButton::toggled, this, &OBSSourceViewer::SetPinned);

	headerLayout->addWidget(titleLabel);
	headerLayout->addWidget(pinButton);
	rootLayout->addWidget(header);

	stack = new QStackedWidget(this);
	emptyLabel = new QLabel(tr("Select a source to preview"), stack);
	emptyLabel->setAlignment(Qt::AlignCenter);
	emptyLabel->setObjectName(QStringLiteral("sourceViewerEmpty"));

	display = new OBSQTDisplay(stack);
	display->setObjectName(QStringLiteral("sourceViewerDisplay"));
	display->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(display, &QWidget::customContextMenuRequested, this, &OBSSourceViewer::OnContextMenuRequested);

	auto addDrawCallback = [this]() {
		obs_display_add_draw_callback(display->GetDisplay(), OBSRender, this);
		obs_display_set_background_color(display->GetDisplay(), 0x000000);
	};
	connect(display, &OBSQTDisplay::DisplayCreated, this, addDrawCallback);

	stack->addWidget(emptyLabel);
	stack->addWidget(display);
	rootLayout->addWidget(stack, 1);

	ready = true;
	UpdateHeader();
}

OBSSourceViewer::~OBSSourceViewer()
{
	ready = false;
	if (display && display->GetDisplay()) {
		obs_display_remove_draw_callback(display->GetDisplay(), OBSRender, this);
	}
	ReleaseCurrentSource();
}

void OBSSourceViewer::ReleaseCurrentSource()
{
	sigs.clear();
	OBSSource current = GetSource();
	if (current) {
		obs_source_dec_showing(current);
	}
	weakSource = nullptr;
}

void OBSSourceViewer::SetSource(obs_source_t *source)
{
	if (pinned && GetSource()) {
		return;
	}

	OBSSource current = GetSource();
	if (current == source) {
		return;
	}

	ReleaseCurrentSource();

	if (source) {
		weakSource = OBSGetWeakRef(source);
		obs_source_inc_showing(source);
		sigs.emplace_back(obs_source_get_signal_handler(source), "rename", OBSSourceRenamed, this);
		sigs.emplace_back(obs_source_get_signal_handler(source), "destroy", OBSSourceDestroyed, this);
	}

	UpdateHeader();
}

void OBSSourceViewer::ClearSource()
{
	if (pinned) {
		return;
	}
	ReleaseCurrentSource();
	UpdateHeader();
}

OBSSource OBSSourceViewer::GetSource() const
{
	return OBSGetStrongRef(weakSource);
}

bool OBSSourceViewer::IsPinned() const
{
	return pinned;
}

void OBSSourceViewer::SetPinned(bool p)
{
	pinned = p;
	if (pinButton && pinButton->isChecked() != p) {
		QSignalBlocker sb(pinButton);
		pinButton->setChecked(p);
	}
	if (pinButton) {
		pinButton->setText(p ? tr("Pinned") : tr("Pin"));
	}
	if (!p) {
		if (OBSBasic *main = OBSBasic::Get()) {
			main->UpdateSourceViewer();
		}
	}
}

void OBSSourceViewer::UpdateHeader()
{
	OBSSource source = GetSource();
	if (source) {
		titleLabel->setText(QT_UTF8(obs_source_get_name(source)));
		stack->setCurrentWidget(display);
	} else {
		titleLabel->setText(tr("Source Viewer"));
		stack->setCurrentWidget(emptyLabel);
	}
}

void OBSSourceViewer::OnSourceRenamed(QString newName)
{
	titleLabel->setText(newName);
}

void OBSSourceViewer::OnSourceDestroyed()
{
	pinned = false;
	if (pinButton) {
		QSignalBlocker sb(pinButton);
		pinButton->setChecked(false);
		pinButton->setText(tr("Pin"));
	}
	ReleaseCurrentSource();
	UpdateHeader();
}

void OBSSourceViewer::OnContextMenuRequested(const QPoint &pos)
{
	OBSSource source = GetSource();
	QMenu menu(this);

	QAction *pinAct = menu.addAction(tr("Pin Current Source"));
	pinAct->setCheckable(true);
	pinAct->setChecked(pinned);
	connect(pinAct, &QAction::toggled, this, &OBSSourceViewer::SetPinned);

	if (source) {
		menu.addSeparator();
		if (OBSBasic *main = OBSBasic::Get()) {
			menu.addAction(QTStr("Properties"), main, [main, source]() {
				main->CreatePropertiesWindow(source);
			});
			menu.addAction(QTStr("Filters"), main, [main, source]() {
				main->CreateFiltersWindow(source);
			});
			menu.addAction(QTStr("Projector.Open.Source"), main, [main, source]() {
				main->OpenProjector(source, -1, ProjectorType::Source);
			});
		}
	}

	if (OBSBasic *main = OBSBasic::Get()) {
		menu.addSeparator();
		QAction *aot = menu.addAction(QTStr("Basic.MainMenu.View.AlwaysOnTop"));
		aot->setCheckable(true);
		aot->setChecked(IsAlwaysOnTop(main));
		connect(aot, &QAction::triggered, main, &OBSBasic::on_actionAlwaysOnTop_triggered);
	}

	menu.exec(display->mapToGlobal(pos));
}

void OBSSourceViewer::OBSRender(void *data, uint32_t cx, uint32_t cy)
{
	OBSSourceViewer *viewer = static_cast<OBSSourceViewer *>(data);
	if (!viewer || !viewer->ready || cx == 0 || cy == 0) {
		return;
	}

	OBSSource source = viewer->GetSource();
	if (!source) {
		return;
	}

	uint32_t targetCX = std::max(obs_source_get_width(source), 1u);
	uint32_t targetCY = std::max(obs_source_get_height(source), 1u);

	int x, y;
	float scale;
	GetScaleAndCenterPos(targetCX, targetCY, cx, cy, x, y, scale);

	int newCX = int(scale * float(targetCX));
	int newCY = int(scale * float(targetCY));

	startRegion(x, y, newCX, newCY, 0.0f, float(targetCX), 0.0f, float(targetCY));
	obs_source_video_render(source);
	endRegion();
}

void OBSSourceViewer::OBSSourceRenamed(void *data, calldata_t *params)
{
	OBSSourceViewer *viewer = static_cast<OBSSourceViewer *>(data);
	QString newName = QString::fromUtf8(calldata_string(params, "new_name"));
	QMetaObject::invokeMethod(viewer, &OBSSourceViewer::OnSourceRenamed, Qt::QueuedConnection, newName);
}

void OBSSourceViewer::OBSSourceDestroyed(void *data, calldata_t *)
{
	OBSSourceViewer *viewer = static_cast<OBSSourceViewer *>(data);
	QMetaObject::invokeMethod(viewer, &OBSSourceViewer::OnSourceDestroyed, Qt::QueuedConnection);
}
