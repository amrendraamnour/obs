#include "OBSDock.hpp"

#include <widgets/OBSBasic.hpp>

#include <QCheckBox>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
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

	UpdateGlassAppearance();
	connect(App(), &OBSApp::StyleChanged, this, &OBSDock::UpdateGlassAppearance);
	connect(this, &QDockWidget::topLevelChanged, this, [this](bool) { UpdateGlassAppearance(); });
}

void OBSDock::UpdateGlassAppearance()
{
	const OBSTheme *theme = App() ? App()->GetTheme() : nullptr;
	const bool isGlass = theme && theme->id.contains("Glass", Qt::CaseInsensitive);
	const bool floating = isFloating();
	const bool wasVisible = isVisible();

	if (floating) {
		if (!emptyTitleBar) {
			emptyTitleBar = new QWidget(this);
			emptyTitleBar->setFixedHeight(0);
		}
		if (titleBarWidget() != emptyTitleBar) {
			setTitleBarWidget(emptyTitleBar);
		}
	} else if (emptyTitleBar && titleBarWidget() == emptyTitleBar) {
		setTitleBarWidget(nullptr);
	}

	const bool isFrameless = windowFlags().testFlag(Qt::FramelessWindowHint);
	if (isFrameless != floating) {
		setWindowFlag(Qt::FramelessWindowHint, floating);
		if (wasVisible) {
			show();
		}
	}

	setAttribute(Qt::WA_NoSystemBackground, false);
	if (testAttribute(Qt::WA_TranslucentBackground) != isGlass) {
		setAttribute(Qt::WA_TranslucentBackground, isGlass);
		setAutoFillBackground(!isGlass);
		if (isVisible()) {
			update();
		}
	}
}

void OBSDock::paintEvent(QPaintEvent *event)
{
	const OBSTheme *theme = App() ? App()->GetTheme() : nullptr;
	const bool isGlass = theme && theme->id.contains("Glass", Qt::CaseInsensitive);
	if (isGlass && isFloating()) {
		QPainter p(this);
		p.setCompositionMode(QPainter::CompositionMode_Source);
		p.fillRect(rect(), Qt::transparent);
		return;
	}
	QDockWidget::paintEvent(event);
}

bool OBSDock::StartDockDrag(const QPoint &globalPos)
{
	if (!isFloating()) {
		return false;
	}
	if (QWindow *win = windowHandle()) {
		if (win->startSystemMove()) {
			return true;
		}
	}
	dragging = true;
	dragOffset = globalPos - frameGeometry().topLeft();
	return true;
}

void OBSDock::InstallDragFilters()
{
	if (filtersInstalled) {
		return;
	}
	filtersInstalled = true;
	const QList<QWidget *> children = findChildren<QWidget *>();
	for (QWidget *child : children) {
		child->installEventFilter(this);
	}
}

bool OBSDock::eventFilter(QObject *watched, QEvent *event)
{
	if (isFloating()) {
		if (event->type() == QEvent::MouseButtonDblClick) {
			QMouseEvent *me = static_cast<QMouseEvent *>(event);
			if (me->button() == Qt::LeftButton && StartDockDrag(me->globalPosition().toPoint())) {
				return true;
			}
		} else if (dragging && event->type() == QEvent::MouseMove) {
			QMouseEvent *me = static_cast<QMouseEvent *>(event);
			if (me->buttons() & Qt::LeftButton) {
				move(me->globalPosition().toPoint() - dragOffset);
				return true;
			}
		} else if (dragging && event->type() == QEvent::MouseButtonRelease) {
			QMouseEvent *me = static_cast<QMouseEvent *>(event);
			if (me->button() == Qt::LeftButton) {
				dragging = false;
				return true;
			}
		}
	}
	return QDockWidget::eventFilter(watched, event);
}

void OBSDock::contextMenuEvent(QContextMenuEvent *event)
{
	OBSBasic *main = OBSBasic::Get();
	if (!main) {
		QDockWidget::contextMenuEvent(event);
		return;
	}

	QMenu menu(this);
	QAction *aot = menu.addAction(QTStr("Basic.MainMenu.View.AlwaysOnTop"));
	aot->setCheckable(true);
	aot->setChecked(IsAlwaysOnTop(main));
	connect(aot, &QAction::triggered, main, &OBSBasic::on_actionAlwaysOnTop_triggered);
	menu.exec(event->globalPos());
}

void OBSDock::mouseDoubleClickEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton && StartDockDrag(event->globalPosition().toPoint())) {
		event->accept();
		return;
	}
	QDockWidget::mouseDoubleClickEvent(event);
}

void OBSDock::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton && StartDockDrag(event->globalPosition().toPoint())) {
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
	InstallDragFilters();
}
