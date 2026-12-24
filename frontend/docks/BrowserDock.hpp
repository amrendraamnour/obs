#pragma once

#include "OBSDock.hpp"

#include <browser-panel.hpp>

#include <QColor>
#include <QPalette>
#include <QVBoxLayout>
#include <QWidget>

extern QCef *cef;
extern QCefCookieManager *panel_cookies;

class BrowserDock : public OBSDock {
	Q_OBJECT

private:
	QString title;

public:
	inline BrowserDock() : OBSDock(nullptr, true) { setAttribute(Qt::WA_NativeWindow); }
	inline BrowserDock(const QString &title_) : OBSDock(title_, nullptr, true)
	{
		title = title_;
		setAttribute(Qt::WA_NativeWindow);
	}

	QScopedPointer<QCefWidget> cefWidget;

private:
	QWidget *browserHolder = nullptr;
	QVBoxLayout *browserLayout = nullptr;
	QWidget *dragBar = nullptr;

public:
	inline void SetWidget(QCefWidget *widget_)
	{
		if (!widget_) {
			if (browserLayout && cefWidget) {
				browserLayout->removeWidget(cefWidget.data());
			}
			cefWidget.reset();
			if (browserHolder) {
				setWidget(nullptr);
				delete browserHolder;
				browserHolder = nullptr;
				browserLayout = nullptr;
				dragBar = nullptr;
			}
			return;
		}

		if (!browserHolder) {
			browserHolder = new QWidget(this);
			browserHolder->setObjectName(QStringLiteral("browserDockContentHolder"));
			browserHolder->setAutoFillBackground(true);

			browserLayout = new QVBoxLayout(browserHolder);
			browserLayout->setContentsMargins(6, 6, 6, 6);
			browserLayout->setSpacing(0);

			// A nearly invisible, opaque strip provides a reliable native drag
			// target without covering any part of the browser page.
			dragBar = new QWidget(browserHolder);
			dragBar->setObjectName(QStringLiteral("browserDockDragBar"));
			dragBar->setFixedHeight(8);
			dragBar->setAutoFillBackground(true);
			dragBar->setCursor(Qt::SizeAllCursor);

			const QColor base = browserHolder->palette().color(QPalette::Window);
			const QColor mid = browserHolder->palette().color(QPalette::Mid);
			QPalette barPalette = dragBar->palette();
			barPalette.setColor(QPalette::Window,
					    QColor((base.red() * 15 + mid.red()) / 16,
						   (base.green() * 15 + mid.green()) / 16,
						   (base.blue() * 15 + mid.blue()) / 16));
			dragBar->setPalette(barPalette);

			browserLayout->addWidget(widget_, 1);
			browserLayout->addWidget(dragBar, 0);
			setWidget(browserHolder);
		} else {
			browserLayout->insertWidget(0, widget_, 1);
		}

		cefWidget.reset(widget_);
	}

	inline void setTitle(const QString &title_) { title = title_; }

	void closeEvent(QCloseEvent *event) override;
	void showEvent(QShowEvent *event) override;
};
