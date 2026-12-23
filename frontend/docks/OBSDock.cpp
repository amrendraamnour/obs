#include "OBSDock.hpp"

#include <widgets/OBSBasic.hpp>

#include <QCheckBox>
#include <QMessageBox>
#include <QMouseEvent>
#include <QWindow>

#include "moc_OBSDock.cpp"

OBSDock::OBSDock(QWidget *parent) : QDockWidget(parent)
{
	InitFloatingDock();
}

OBSDock::OBSDock(const QString &title, QWidget *parent) : QDockWidget(title, parent)
{
	InitFloatingDock();
}

void OBSDock::InitFloatingDock()
{
	// Keep every dock as an independent floating panel that can be placed anywhere
	// without snapping back into the main viewer window.
	setAllowedAreas(Qt::NoDockWidgetArea);
	setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable |
		    QDockWidget::DockWidgetFloatable);
	setProperty("ecammFloatingDock", true);
}

void OBSDock::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton && isFloating()) {
		if (QWindow *win = windowHandle()) {
			if (win->startSystemMove()) {
				event->accept();
				return;
			}
		}
		dragging = true;
		dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
		event->accept();
		return;
	}
	QDockWidget::mousePressEvent(event);
}

void OBSDock::mouseMoveEvent(QMouseEvent *event)
{
	if (dragging && (event->buttons() & Qt::LeftButton) && isFloating()) {
		move(event->globalPosition().toPoint() - dragOffset);
		event->accept();
		return;
	}
	QDockWidget::mouseMoveEvent(event);
}

void OBSDock::mouseReleaseEvent(QMouseEvent *event)
{
	if (dragging && event->button() == Qt::LeftButton) {
		dragging = false;
		event->accept();
		return;
	}
	QDockWidget::mouseReleaseEvent(event);
}

void OBSDock::closeEvent(QCloseEvent *event)
{
	auto msgBox = []() {
		QMessageBox msgbox(App()->GetMainWindow());
		msgbox.setWindowTitle(QTStr("DockCloseWarning.Title"));
		msgbox.setText(QTStr("DockCloseWarning.Text"));
		msgbox.setIcon(QMessageBox::Icon::Information);
		msgbox.addButton(QMessageBox::Ok);

		QCheckBox *cb = new QCheckBox(QTStr("DoNotShowAgain"));
		msgbox.setCheckBox(cb);

		msgbox.exec();

		if (cb->isChecked()) {
			config_set_bool(App()->GetUserConfig(), "General", "WarnedAboutClosingDocks", true);
			config_save_safe(App()->GetUserConfig(), "tmp", nullptr);
		}
	};

	bool warned = config_get_bool(App()->GetUserConfig(), "General", "WarnedAboutClosingDocks");
	if (!OBSBasic::Get()->isClosing() && !warned) {
		QMetaObject::invokeMethod(App(), &OBSApp::Exec, Qt::QueuedConnection, msgBox);
	}

	QDockWidget::closeEvent(event);

	if (widget() && event->isAccepted()) {
		QEvent widgetEvent(QEvent::Type(QEvent::User + QEvent::Close));
		qApp->sendEvent(widget(), &widgetEvent);
	}
}

void OBSDock::showEvent(QShowEvent *event)
{
	QDockWidget::showEvent(event);
}
