/******************************************************************************
    Copyright (C) 2023 by Lain Bailey <lain@obsproject.com>
                          Zachary Lund <admin@computerquip.com>
                          Philippe Groarke <philippe.groarke@gmail.com>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
******************************************************************************/

#include "OBSBasic.hpp"
#include "OBSSourceViewer.hpp"

#include <dialogs/OBSThemeCustomizer.hpp>
#include <qt-wrappers.hpp>
#include <QScreen>

void setupDockAction(QDockWidget *dock)
{
	QAction *action = dock->toggleViewAction();

	auto neverDisable = [action]() {
		QSignalBlocker block(action);
		action->setEnabled(true);
	};

	auto newToggleView = [dock](bool check) {
		QSignalBlocker block(dock);
		dock->setVisible(check);
	};

	// Replace the slot connected by default
	QObject::disconnect(action, &QAction::triggered, nullptr, 0);
	QObject::connect(action, &QAction::triggered, dock, newToggleView);

	// Make the action unable to be disabled
	QObject::connect(action, &QAction::enabledChanged, action, neverDisable);
}

void OBSBasic::on_resetDocks_triggered(bool force)
{
#ifdef BROWSER_AVAILABLE
	if ((extraDocks.size() || extraCustomDocks.size() || extraBrowserDocks.size()) && !force)
#else
	if ((extraDocks.size() || extraCustomDocks.size()) && !force)
#endif
	{
		QMessageBox::StandardButton button =
			OBSMessageBox::question(this, QTStr("ResetUIWarning.Title"), QTStr("ResetUIWarning.Text"));

		if (button == QMessageBox::No) {
			return;
		}
	}

#define RESET_DOCKLIST(dockList)                                                                               \
	for (int i = dockList.size() - 1; i >= 0; i--) {                                                       \
		dockList[i]->setVisible(true);                                                                 \
		dockList[i]->setFloating(true);                                                                \
		dockList[i]->move(frameGeometry().topLeft() + rect().center() - dockList[i]->rect().center()); \
		dockList[i]->setVisible(false);                                                                \
	}

	RESET_DOCKLIST(extraDocks)
	RESET_DOCKLIST(extraCustomDocks)
#ifdef BROWSER_AVAILABLE
	RESET_DOCKLIST(extraBrowserDocks)
#endif
#undef RESET_DOCKLIST

	restoreState(startingDockLayout);
	ui->sideDocks->setChecked(true);

	auto floatSeparateDock = [](QDockWidget *dock, bool visible, const QRect &geom) {
		if (!dock) {
			return;
		}
		dock->setAllowedAreas(Qt::NoDockWidgetArea);
		dock->setFloating(true);
		dock->setVisible(visible);
		if (visible && geom.isValid()) {
			dock->setGeometry(geom);
		}
	};

	QScreen *scr = screen() ? screen() : QGuiApplication::primaryScreen();
	QRect avail = scr ? scr->availableGeometry() : QRect(0, 0, 1440, 900);

	const int margin = 12;
	const int leftColW = std::clamp(avail.width() * 18 / 100, 220, 280);
	const int rightColW = std::clamp(avail.width() * 22 / 100, 280, 360);
	const int bottomRowH = std::clamp(avail.height() * 22 / 100, 170, 230);

	const int viewerW = std::max(480, avail.width() - leftColW - rightColW - margin * 4);
	const int viewerH = std::max(320, avail.height() - bottomRowH - margin * 3);
	const int viewerX = avail.left() + leftColW + margin * 2;
	const int viewerY = avail.top() + margin;

	setGeometry(viewerX, viewerY, viewerW, viewerH);

	const int leftX = avail.left() + margin;
	const int leftHalfH = (viewerH - margin) / 2;
	floatSeparateDock(ui->scenesDock, true, QRect(leftX, viewerY, leftColW, leftHalfH));
	floatSeparateDock(ui->sourcesDock, true,
			  QRect(leftX, viewerY + leftHalfH + margin, leftColW, viewerH - leftHalfH - margin));

	const int rightX = viewerX + viewerW + margin;
	const int rightTopH = viewerH * 52 / 100;
	floatSeparateDock(sourceViewerDock, true, QRect(rightX, viewerY, rightColW, rightTopH));
	floatSeparateDock(controlsDock, true,
			  QRect(rightX, viewerY + rightTopH + margin, rightColW, viewerH - rightTopH - margin));

	const int bottomY = viewerY + viewerH + margin;
	const int mixerW = avail.width() * 55 / 100;
	const int transW = avail.width() - mixerW - margin * 3;
	floatSeparateDock(ui->mixerDock, true, QRect(leftX, bottomY, mixerW, bottomRowH));
	floatSeparateDock(ui->transitionsDock, true, QRect(leftX + mixerW + margin, bottomY, transW, bottomRowH));

	floatSeparateDock(statsDock, false, QRect());

	activateWindow();
}

void OBSBasic::UpdateSourceViewer()
{
	if (!sourceViewer) {
		return;
	}

	OBSSceneItem item = GetCurrentSceneItem();
	if (item) {
		obs_source_t *source = obs_sceneitem_get_source(item);
		sourceViewer->SetSource(source);
	} else {
		sourceViewer->ClearSource();
	}
}

void OBSBasic::ToggleMenuBar()
{
	bool next = !ui->menubar->isVisible();
	ui->menubar->setVisible(next);
	config_set_bool(App()->GetUserConfig(), "BasicWindow", "ShowMenuBar", next);
	config_save_safe(App()->GetUserConfig(), "tmp", nullptr);
}

void OBSBasic::ApplyEcammTheme()
{
	EcammThemeSettings s = EcammThemeSettings::Load();

	double winOpacity = s.enabled ? (double(s.opacity) / 100.0) : 1.0;
	setWindowOpacity(winOpacity);
	const QList<QDockWidget *> docks = findChildren<QDockWidget *>();
	for (QDockWidget *d : docks) {
		if (d) {
			d->setWindowOpacity(winOpacity);
		}
	}

	if (!s.enabled) {
		setStyleSheet(QString());
		for (QDockWidget *d : docks) {
			if (d) {
				d->setStyleSheet(QString());
			}
		}
		return;
	}

	const QString bg = s.bgColor.name(QColor::HexRgb);
	const QString hl = s.highlightColor.name(QColor::HexRgb);
	const QString active = s.activeColor.name(QColor::HexRgb);
	const QString inactive = s.inactiveColor.name(QColor::HexRgb);
	const int r = s.cornerRadius;

	QString qss = QString(
			      "QMainWindow, QDockWidget, QDockWidget > QWidget { background-color: %1; }"
			      "QDockWidget { border: 1px solid %4; border-radius: %5px; }"
			      "QDockWidget::title { background-color: %4; border-top-left-radius: %5px; border-top-right-radius: %5px; padding: 5px 8px; }"
			      "QPushButton { background-color: %4; border-radius: %5px; padding: 4px 10px; }"
			      "QPushButton:hover { background-color: %2; }"
			      "QPushButton:checked, QPushButton:pressed { background-color: %3; }"
			      "QListWidget, QTreeView { background-color: %1; border: 1px solid %4; border-radius: %5px; }"
			      "QListWidget::item:selected, QTreeView::item:selected { background-color: %2; }"
			      "QListWidget::item:hover, QTreeView::item:hover { background-color: %4; }"
			      "#sourceViewerHeader { background-color: %4; border-bottom: 1px solid %3; }")
			      .arg(bg, hl, active, inactive)
			      .arg(r);

	setStyleSheet(qss);
	for (QDockWidget *d : docks) {
		if (d) {
			d->setStyleSheet(qss);
		}
	}
}

void OBSBasic::OpenThemeCustomizer()
{
	OBSThemeCustomizer dlg(this);
	dlg.exec();
}

void OBSBasic::on_lockDocks_toggled(bool lock)
{
	QDockWidget::DockWidgetFeatures features =
		lock ? QDockWidget::NoDockWidgetFeatures
		     : (QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable |
			QDockWidget::DockWidgetFloatable);

	QDockWidget::DockWidgetFeatures mainFeatures = features;
	mainFeatures &= ~QDockWidget::QDockWidget::DockWidgetClosable;

	ui->scenesDock->setFeatures(mainFeatures);
	ui->sourcesDock->setFeatures(mainFeatures);
	ui->mixerDock->setFeatures(mainFeatures);
	ui->transitionsDock->setFeatures(mainFeatures);
	controlsDock->setFeatures(mainFeatures);
	if (sourceViewerDock) {
		sourceViewerDock->setFeatures(features);
	}
	statsDock->setFeatures(features);

	for (int i = extraDocks.size() - 1; i >= 0; i--) {
		extraDocks[i]->setFeatures(features);
	}

	for (int i = extraCustomDocks.size() - 1; i >= 0; i--) {
		extraCustomDocks[i]->setFeatures(features);
	}

#ifdef BROWSER_AVAILABLE
	for (int i = extraBrowserDocks.size() - 1; i >= 0; i--) {
		extraBrowserDocks[i]->setFeatures(features);
	}
#endif
}

void OBSBasic::on_sideDocks_toggled(bool side)
{
	config_set_bool(App()->GetUserConfig(), "BasicWindow", "SideDocks", side);

	setDockCornersVertical(side);
}

void OBSBasic::AddDockWidget(QDockWidget *dock, Qt::DockWidgetArea area, bool extraBrowser)
{
	if (dock->objectName().isEmpty()) {
		return;
	}

	bool lock = ui->lockDocks->isChecked();
	QDockWidget::DockWidgetFeatures features =
		lock ? QDockWidget::NoDockWidgetFeatures
		     : (QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable |
			QDockWidget::DockWidgetFloatable);

	setupDockAction(dock);
	dock->setFeatures(features);
	dock->setAllowedAreas(Qt::NoDockWidgetArea);
	addDockWidget(area, dock);
	dock->setFloating(true);

#ifdef BROWSER_AVAILABLE
	if (extraBrowser && extraBrowserMenuDocksSeparator.isNull()) {
		extraBrowserMenuDocksSeparator = ui->menuDocks->addSeparator();
	}

	if (!extraBrowser && !extraBrowserMenuDocksSeparator.isNull()) {
		ui->menuDocks->insertAction(extraBrowserMenuDocksSeparator, dock->toggleViewAction());
	} else {
		ui->menuDocks->addAction(dock->toggleViewAction());
	}

	if (extraBrowser) {
		return;
	}
#else
	UNUSED_PARAMETER(extraBrowser);

	ui->menuDocks->addAction(dock->toggleViewAction());
#endif

	extraDockNames.push_back(dock->objectName());
	extraDocks.push_back(std::shared_ptr<QDockWidget>(dock));
}

void OBSBasic::RemoveDockWidget(const QString &name)
{
	if (extraDockNames.contains(name)) {
		int idx = extraDockNames.indexOf(name);
		extraDockNames.removeAt(idx);
		extraDocks[idx].reset();
		extraDocks.removeAt(idx);
	} else if (extraCustomDockNames.contains(name)) {
		int idx = extraCustomDockNames.indexOf(name);
		extraCustomDockNames.removeAt(idx);
		removeDockWidget(extraCustomDocks[idx]);
		extraCustomDocks.removeAt(idx);
	}
}

bool OBSBasic::IsDockObjectNameUsed(const QString &name)
{
	QStringList list;
	list << "scenesDock"
	     << "sourcesDock"
	     << "mixerDock"
	     << "transitionsDock"
	     << "controlsDock"
	     << "statsDock";
	list << extraDockNames;
	list << extraCustomDockNames;

	return list.contains(name);
}

void OBSBasic::AddCustomDockWidget(QDockWidget *dock)
{
	// Prevent the object name from being changed
	connect(dock, &QObject::objectNameChanged, this, &OBSBasic::RepairCustomExtraDockName);

	bool lock = ui->lockDocks->isChecked();
	QDockWidget::DockWidgetFeatures features =
		lock ? QDockWidget::NoDockWidgetFeatures
		     : (QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable |
			QDockWidget::DockWidgetFloatable);

	dock->setFeatures(features);
	addDockWidget(Qt::RightDockWidgetArea, dock);

	extraCustomDockNames.push_back(dock->objectName());
	extraCustomDocks.push_back(dock);
}

void OBSBasic::setDockCornersVertical(bool vertical)
{
	if (vertical) {
		setCorner(Qt::TopLeftCorner, Qt::LeftDockWidgetArea);
		setCorner(Qt::TopRightCorner, Qt::RightDockWidgetArea);
		setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
		setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
	} else {
		setCorner(Qt::TopLeftCorner, Qt::TopDockWidgetArea);
		setCorner(Qt::TopRightCorner, Qt::TopDockWidgetArea);
		setCorner(Qt::BottomLeftCorner, Qt::BottomDockWidgetArea);
		setCorner(Qt::BottomRightCorner, Qt::BottomDockWidgetArea);
	}
}

void OBSBasic::RepairCustomExtraDockName()
{
	// FIXME: https://github.com/obsproject/obs-studio/issues/13444
	// sender() is a brittle and outdated way to work with signals/slots.
	QDockWidget *dock = qobject_cast<QDockWidget *>(sender());
	if (!dock) {
		return;
	}
	int idx = extraCustomDocks.indexOf(dock);
	QSignalBlocker block(dock);

	if (idx == -1) {
		blog(LOG_WARNING, "A custom dock got its object name changed");
		return;
	}

	blog(LOG_WARNING, "The custom dock '%s' got its object name restored", QT_TO_UTF8(extraCustomDockNames[idx]));

	dock->setObjectName(extraCustomDockNames[idx]);
}
