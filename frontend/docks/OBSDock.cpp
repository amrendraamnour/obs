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
		setWindowFlag(Qt::NoDropShadowWindowHint, floating);
		if (wasVisible) {
			show();
		}
	}

	const bool isBrowserDock = inherits("BrowserDock");
	const int margin = (floating && isBrowserDock) ? 6 : 0;
	setContentsMargins(margin, margin, margin, margin);
	if (widget() && !isBrowserDock) {
		widget()->setContentsMargins(0, 0, 0, 0);
	}

	const bool useTranslucent = isGlass && !isBrowserDock;
	setAttribute(Qt::WA_Hover, floating);
	setMouseTracking(floating);
	setAttribute(Qt::WA_NoSystemBackground, false);
	if (testAttribute(Qt::WA_TranslucentBackground) != useTranslucent) {
		setAttribute(Qt::WA_TranslucentBackground, useTranslucent);
		setAutoFillBackground(!useTranslucent);
		if (isVisible()) {
			update();
		}
	}
}

void OBSDock::paintEvent(QPaintEvent *event)
{
	const OBSTheme *theme = App() ? App()->GetTheme() : nullptr;
	const bool isGlass = theme && theme->id.contains("Glass", Qt::CaseInsensitive);
	if (isGlass && isFloating() && !inherits("BrowserDock")) {
		// Alpha=1 is visually transparent (no solid background) while keeping
		// Windows hit-testing active so clicks never pass through to Desktop.
		QPainter p(this);
		p.setCompositionMode(QPainter::CompositionMode_Source);
		p.fillRect(rect(), QColor(0, 0, 0, 1));
		return;
	}
	QDockWidget::paintEvent(event);
}

Qt::Edges OBSDock::ResizeEdgesAt(const QPoint &localPos) const
{
	constexpr int margin = 8;
	Qt::Edges edges;
	if (localPos.x() <= margin)
		edges |= Qt::LeftEdge;
	else if (localPos.x() >= width() - margin)
		edges |= Qt::RightEdge;
	if (localPos.y() <= margin)
		edges |= Qt::TopEdge;
	else if (localPos.y() >= height() - margin)
		edges |= Qt::BottomEdge;
	return edges;
}

void OBSDock::UpdateCursorForPos(const QPoint &localPos)
{
	if (!isFloating()) {
		unsetCursor();
		return;
	}
	Qt::Edges edges = ResizeEdgesAt(localPos);
	if ((edges == (Qt::LeftEdge | Qt::TopEdge)) || (edges == (Qt::RightEdge | Qt::BottomEdge))) {
		setCursor(Qt::SizeFDiagCursor);
	} else if ((edges == (Qt::RightEdge | Qt::TopEdge)) || (edges == (Qt::LeftEdge | Qt::BottomEdge))) {
		setCursor(Qt::SizeBDiagCursor);
	} else if (edges & (Qt::LeftEdge | Qt::RightEdge)) {
		setCursor(Qt::SizeHorCursor);
	} else if (edges & (Qt::TopEdge | Qt::BottomEdge)) {
		setCursor(Qt::SizeVerCursor);
	} else {
		unsetCursor();
	}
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

bool OBSDock::StartDockResize(Qt::Edges edges, const QPoint &globalPos)
{
	if (!isFloating() || !edges) {
		return false;
	}
	if (QWindow *win = windowHandle()) {
		if (win->startSystemResize(edges)) {
			return true;
		}
	}
	resizing = true;
	resizeEdges = edges;
	resizeStartPos = globalPos;
	resizeStartGeom = geometry();
	return true;
}

void OBSDock::InstallDragFilters()
{
	if (filtersInstalled || inherits("BrowserDock")) {
		return;
	}
	filtersInstalled = true;
	const QList<QWidget *> children = findChildren<QWidget *>();
	for (QWidget *child : children) {
		child->setMouseTracking(true);
		child->installEventFilter(this);
	}
}

bool OBSDock::eventFilter(QObject *watched, QEvent *event)
{
	if (isFloating()) {
		if (event->type() == QEvent::MouseMove) {
			QMouseEvent *me = static_cast<QMouseEvent *>(event);
			const QPoint globalPos = me->globalPosition().toPoint();
			if (resizing && (me->buttons() & Qt::LeftButton)) {
				const QPoint delta = globalPos - resizeStartPos;
				QRect g = resizeStartGeom;
				if (resizeEdges & Qt::LeftEdge)
					g.setLeft(std::min(g.right() - minimumWidth(), g.left() + delta.x()));
				if (resizeEdges & Qt::RightEdge)
					g.setRight(std::max(g.left() + minimumWidth(), g.right() + delta.x()));
				if (resizeEdges & Qt::TopEdge)
					g.setTop(std::min(g.bottom() - minimumHeight(), g.top() + delta.y()));
				if (resizeEdges & Qt::BottomEdge)
					g.setBottom(std::max(g.top() + minimumHeight(), g.bottom() + delta.y()));
				setGeometry(g);
				return true;
			}
			if (dragging && (me->buttons() & Qt::LeftButton)) {
				move(globalPos - dragOffset);
				return true;
			}
			UpdateCursorForPos(mapFromGlobal(globalPos));
		} else if (event->type() == QEvent::MouseButtonPress) {
			QMouseEvent *me = static_cast<QMouseEvent *>(event);
			if (me->button() == Qt::LeftButton) {
				const QPoint globalPos = me->globalPosition().toPoint();
				Qt::Edges edges = ResizeEdgesAt(mapFromGlobal(globalPos));
				if (edges && StartDockResize(edges, globalPos)) {
					return true;
				}
			}
		} else if (event->type() == QEvent::MouseButtonDblClick) {
			QMouseEvent *me = static_cast<QMouseEvent *>(event);
			if (me->button() == Qt::LeftButton && StartDockDrag(me->globalPosition().toPoint())) {
				return true;
			}
		} else if ((dragging || resizing) && event->type() == QEvent::MouseButtonRelease) {
			QMouseEvent *me = static_cast<QMouseEvent *>(event);
			if (me->button() == Qt::LeftButton) {
				dragging = false;
				resizing = false;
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
	if (event->button() == Qt::LeftButton && isFloating()) {
		const QPoint globalPos = event->globalPosition().toPoint();
		Qt::Edges edges = ResizeEdgesAt(event->position().toPoint());
		if (edges && StartDockResize(edges, globalPos)) {
			event->accept();
			return;
		}
		if (StartDockDrag(globalPos)) {
			event->accept();
			return;
		}
	}
	QDockWidget::mousePressEvent(event);
}

void OBSDock::mouseMoveEvent(QMouseEvent *event)
{
	const QPoint globalPos = event->globalPosition().toPoint();
	if (resizing && (event->buttons() & Qt::LeftButton) && isFloating()) {
		const QPoint delta = globalPos - resizeStartPos;
		QRect g = resizeStartGeom;
		if (resizeEdges & Qt::LeftEdge)
			g.setLeft(std::min(g.right() - minimumWidth(), g.left() + delta.x()));
		if (resizeEdges & Qt::RightEdge)
			g.setRight(std::max(g.left() + minimumWidth(), g.right() + delta.x()));
		if (resizeEdges & Qt::TopEdge)
			g.setTop(std::min(g.bottom() - minimumHeight(), g.top() + delta.y()));
		if (resizeEdges & Qt::BottomEdge)
			g.setBottom(std::max(g.top() + minimumHeight(), g.bottom() + delta.y()));
		setGeometry(g);
		event->accept();
		return;
	}
	if (dragging && (event->buttons() & Qt::LeftButton) && isFloating()) {
		move(globalPos - dragOffset);
		event->accept();
		return;
	}
	UpdateCursorForPos(event->position().toPoint());
	QDockWidget::mouseMoveEvent(event);
}

void OBSDock::mouseReleaseEvent(QMouseEvent *event)
{
	if ((dragging || resizing) && event->button() == Qt::LeftButton) {
		dragging = false;
		resizing = false;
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
