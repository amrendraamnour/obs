#pragma once

#include <QDockWidget>
#include <QPoint>

class QCloseEvent;
class QContextMenuEvent;
class QEvent;
class QMouseEvent;
class QShowEvent;
class QString;

class OBSDock : public QDockWidget {
	Q_OBJECT

public:
	OBSDock(QWidget *parent = nullptr, bool browserDock = false);
	OBSDock(const QString &title, QWidget *parent = nullptr, bool browserDock = false);
	bool IsBrowserDock() const { return browserDock; }

	virtual void closeEvent(QCloseEvent *event) override;
	virtual void showEvent(QShowEvent *event) override;
	virtual bool eventFilter(QObject *watched, QEvent *event) override;

protected:
	void UpdateGlassAppearance();
	virtual void contextMenuEvent(QContextMenuEvent *event) override;
	virtual void paintEvent(QPaintEvent *event) override;
	virtual void mouseDoubleClickEvent(QMouseEvent *event) override;
	virtual void mousePressEvent(QMouseEvent *event) override;
	virtual void mouseMoveEvent(QMouseEvent *event) override;
	virtual void mouseReleaseEvent(QMouseEvent *event) override;

private:
	void InitFloatingDock();
	void InstallDragFilters();
	Qt::Edges ResizeEdgesAt(const QPoint &localPos) const;
	void UpdateCursorForPos(const QPoint &localPos);
	bool StartDockDrag(const QPoint &globalPos);
	bool StartDockResize(Qt::Edges edges, const QPoint &globalPos);

	bool dragging = false;
	bool resizing = false;
	bool rightPressed = false;
	bool rightDragging = false;
	bool filtersInstalled = false;
	bool browserDock = false;
	Qt::Edges resizeEdges;
	QPoint dragOffset;
	QPoint rightPressPos;
	QPoint rightDockStart;
	QPoint resizeStartPos;
	QRect resizeStartGeom;
	QWidget *emptyTitleBar = nullptr;
};
