#pragma once

#include <QDockWidget>
#include <QPoint>

class QCloseEvent;
class QEvent;
class QMouseEvent;
class QShowEvent;
class QString;

class OBSDock : public QDockWidget {
	Q_OBJECT

public:
	OBSDock(QWidget *parent = nullptr);
	OBSDock(const QString &title, QWidget *parent = nullptr);

	virtual void closeEvent(QCloseEvent *event) override;
	virtual void showEvent(QShowEvent *event) override;
	virtual bool eventFilter(QObject *watched, QEvent *event) override;

protected:
	virtual void mouseDoubleClickEvent(QMouseEvent *event) override;
	virtual void mousePressEvent(QMouseEvent *event) override;
	virtual void mouseMoveEvent(QMouseEvent *event) override;
	virtual void mouseReleaseEvent(QMouseEvent *event) override;

private:
	void InitFloatingDock();
	void InstallDragFilters();
	bool StartDockDrag(const QPoint &globalPos);

	bool dragging = false;
	bool filtersInstalled = false;
	QPoint dragOffset;
};
