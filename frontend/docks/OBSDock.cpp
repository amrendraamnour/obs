#include "OBSDock.hpp"

#include <widgets/OBSBasic.hpp>

#include <QAbstractNativeEventFilter>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QList>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPointer>
#include <QWindow>

#ifdef _WIN32
#include <windows.h>
#endif

#include "moc_OBSDock.cpp"

namespace {
QList<QPointer<OBSDock>> g_floatingDocks;

#ifdef _WIN32
void DisableWin11Border(QWidget *w)
{
	if (!w || !w->isWindow()) {
		return;
	}
	using DwmSetWindowAttributeFn = HRESULT(WINAPI *)(HWND, DWORD, LPCVOID, DWORD);
	static DwmSetWindowAttributeFn fn = []() -> DwmSetWindowAttributeFn {
		HMODULE mod = LoadLibraryW(L"dwmapi.dll");
		return mod ? reinterpret_cast<DwmSetWindowAttributeFn>(GetProcAddress(mod, "DwmSetWindowAttribute"))
			   : nullptr;
	}();
	if (!fn) {
		return;
	}
	HWND hwnd = reinterpret_cast<HWND>(w->winId());
	// DWMWA_BORDER_COLOR = 34, DWMWA_COLOR_NONE = 0xFFFFFFFE
	const DWORD borderNone = 0xFFFFFFFE;
	fn(hwnd, 34, &borderNone, sizeof(borderNone));
}

class OBSDockNativeFilter : public QAbstractNativeEventFilter {
public:
	bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override
	{
		if (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG") {
			return false;
		}
		MSG *msg = static_cast<MSG *>(message);
		if (!msg) {
			return false;
		}

		auto findDockForHwnd = [](HWND target) -> OBSDock * {
			for (const QPointer<OBSDock> &dock : g_floatingDocks) {
				if (!dock || !dock->isVisible() || !dock->isFloating()) {
					continue;
				}
				HWND dockHwnd = reinterpret_cast<HWND>(dock->winId());
				if (target == dockHwnd || IsChild(dockHwnd, target)) {
					return dock.data();
				}
			}
			return nullptr;
		};

		switch (msg->message) {
		case WM_RBUTTONDOWN: {
			if (OBSDock *dock = findDockForHwnd(msg->hwnd)) {
				POINT pt;
				GetCursorPos(&pt);
				const QPoint globalPos(pt.x, pt.y);
				const QPoint local = dock->mapFromGlobal(globalPos);
				constexpr int edge = 6;
				constexpr int dragBarHeight = 8;
				const bool inBrowserDragBar = local.x() > edge && local.x() < dock->width() - edge &&
						      local.y() >= dock->height() - edge - dragBarHeight &&
						      local.y() < dock->height() - edge;
				// Browser pages keep their own right-click/context-menu behavior.
				// Only the narrow bottom strip acts as their drag handle.
				if (!dock->IsBrowserDock() || inBrowserDragBar) {
					rightDock = dock;
					rightPressGlobal = globalPos;
					rightDockStart = dock->pos();
					rightDragging = false;
					suppressNextContextMenu = false;
				}
			}
			break;
		}
		case WM_MOUSEMOVE: {
			if (rightDock && (msg->wParam & MK_RBUTTON)) {
				POINT pt;
				GetCursorPos(&pt);
				QPoint cur(pt.x, pt.y);
				QPoint delta = cur - rightPressGlobal;
				if (!rightDragging && delta.manhattanLength() > 5) {
					rightDragging = true;
				}
				if (rightDragging) {
					rightDock->move(rightDockStart + delta);
					if (result) {
						*result = 0;
					}
					return true;
				}
			}
			break;
		}
		case WM_RBUTTONUP: {
			if (rightDock) {
				bool wasDragging = rightDragging;
				rightDock = nullptr;
				rightDragging = false;
				if (wasDragging) {
					suppressNextContextMenu = true;
					if (result) {
						*result = 0;
					}
					return true;
				}
			}
			break;
		}
		case WM_CONTEXTMENU: {
			if (suppressNextContextMenu) {
				suppressNextContextMenu = false;
				if (result) {
					*result = 0;
				}
				return true;
			}
			break;
		}
		case WM_LBUTTONDOWN: {
			if (OBSDock *dock = findDockForHwnd(msg->hwnd)) {
				if (dock->IsBrowserDock()) {
					POINT pt;
					GetCursorPos(&pt);
					QPoint local = dock->mapFromGlobal(QPoint(pt.x, pt.y));
					constexpr int m = 6;
					constexpr int dragBarHeight = 8;
					WPARAM hit = 0;
					bool l = local.x() <= m;
					bool r = local.x() >= dock->width() - m;
					bool t = local.y() <= m;
					bool b = local.y() >= dock->height() - m;
					if (t && l)
						hit = HTTOPLEFT;
					else if (t && r)
						hit = HTTOPRIGHT;
					else if (b && l)
						hit = HTBOTTOMLEFT;
					else if (b && r)
						hit = HTBOTTOMRIGHT;
					else if (l)
						hit = HTLEFT;
					else if (r)
						hit = HTRIGHT;
					else if (t)
						hit = HTTOP;
					else if (b)
						hit = HTBOTTOM;

					// The page sits inside a 6px inset. Its bottom drag bar is
					// immediately inside the bottom resize edge.
					if (hit == 0 && local.x() > m && local.x() < dock->width() - m &&
					    local.y() >= dock->height() - m - dragBarHeight && local.y() < dock->height() - m) {
						hit = HTCAPTION;
					}

					if (hit != 0) {
						ReleaseCapture();
						SendMessage(reinterpret_cast<HWND>(dock->winId()), WM_NCLBUTTONDOWN, hit,
							    MAKELPARAM(pt.x, pt.y));
						if (result) {
							*result = 0;
						}
						return true;
					}
				}
			}
			break;
		}
		default:
			break;
		}
		return false;
	}

private:
	QPointer<OBSDock> rightDock;
	QPoint rightPressGlobal;
	QPoint rightDockStart;
	bool rightDragging = false;
	bool suppressNextContextMenu = false;
};
#endif
} // namespace

OBSDock::OBSDock(QWidget *parent, bool browserDock_) : QDockWidget(parent), browserDock(browserDock_)
{
	InitFloatingDock();
}

OBSDock::OBSDock(const QString &title, QWidget *parent, bool browserDock_) : QDockWidget(title, parent), browserDock(browserDock_)
{
	InitFloatingDock();
}

void OBSDock::InitFloatingDock()
{
	g_floatingDocks.append(this);
#ifdef _WIN32
	static bool filterInstalled = false;
	if (!filterInstalled && qApp) {
		filterInstalled = true;
		qApp->installNativeEventFilter(new OBSDockNativeFilter());
	}
#endif

	// Keep every dock as an independent floating panel that can be placed anywhere
	// without snapping back into the main viewer window.
	setAllowedAreas(Qt::NoDockWidgetArea);
	setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable |
		    QDockWidget::DockWidgetFloatable);
	setProperty("ecammFloatingDock", true);
	setStyleSheet(QStringLiteral("OBSDock, OBSDock > QWidget, OBSDock QScrollArea, AudioMixer { border: none; }"));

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

#ifdef _WIN32
	if (floating) {
		DisableWin11Border(this);
	}
#endif

	const bool isBrowserDock = browserDock;
	setContentsMargins(0, 0, 0, 0);
	if (widget()) {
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
	if (isGlass && isFloating() && !browserDock) {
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
	if (filtersInstalled || browserDock) {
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
			if (rightPressed && (me->buttons() & Qt::RightButton)) {
				const QPoint delta = globalPos - rightPressPos;
				if (!rightDragging && delta.manhattanLength() > 5) {
					rightDragging = true;
				}
				if (rightDragging) {
					move(rightDockStart + delta);
					return true;
				}
			}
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
			if (me->button() == Qt::RightButton) {
				rightPressed = true;
				rightDragging = false;
				rightPressPos = me->globalPosition().toPoint();
				rightDockStart = pos();
			} else if (me->button() == Qt::LeftButton) {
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
		} else if (event->type() == QEvent::MouseButtonRelease) {
			QMouseEvent *me = static_cast<QMouseEvent *>(event);
			if (rightPressed && me->button() == Qt::RightButton) {
				const bool wasRightDragging = rightDragging;
				rightPressed = false;
				rightDragging = false;
				if (wasRightDragging) {
					return true;
				}
			} else if ((dragging || resizing) && me->button() == Qt::LeftButton) {
				dragging = false;
				resizing = false;
				return true;
			}
		} else if (rightDragging && event->type() == QEvent::ContextMenu) {
			return true;
		}
	}
	return QDockWidget::eventFilter(watched, event);
}

void OBSDock::contextMenuEvent(QContextMenuEvent *event)
{
	if (rightDragging) {
		event->accept();
		return;
	}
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
	if (isFloating()) {
		if (event->button() == Qt::RightButton) {
			rightPressed = true;
			rightDragging = false;
			rightPressPos = event->globalPosition().toPoint();
			rightDockStart = pos();
		} else if (event->button() == Qt::LeftButton) {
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
	}
	QDockWidget::mousePressEvent(event);
}

void OBSDock::mouseMoveEvent(QMouseEvent *event)
{
	const QPoint globalPos = event->globalPosition().toPoint();
	if (rightPressed && (event->buttons() & Qt::RightButton) && isFloating()) {
		const QPoint delta = globalPos - rightPressPos;
		if (!rightDragging && delta.manhattanLength() > 5) {
			rightDragging = true;
		}
		if (rightDragging) {
			move(rightDockStart + delta);
			event->accept();
			return;
		}
	}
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
	if (rightPressed && event->button() == Qt::RightButton) {
		const bool wasRightDragging = rightDragging;
		rightPressed = false;
		rightDragging = false;
		if (wasRightDragging) {
			event->accept();
			return;
		}
	}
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
	UpdateGlassAppearance();
	InstallDragFilters();
}
