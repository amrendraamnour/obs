#pragma once

#include "OBSDock.hpp"

#include <browser-panel.hpp>

extern QCef *cef;
extern QCefCookieManager *panel_cookies;

class BrowserDock : public OBSDock {
	Q_OBJECT

private:
	QString title;

public:
	inline BrowserDock() : OBSDock()
	{
		setAttribute(Qt::WA_NativeWindow);
		// OBSDock's constructor runs before BrowserDock is a fully constructed
		// QObject type. Reapply theme attributes now that inherits("BrowserDock")
		// is reliable, preventing Glass from enabling a translucent top-level
		// window on a native CEF dock.
		UpdateGlassAppearance();
	}
	inline BrowserDock(const QString &title_) : OBSDock(title_)
	{
		title = title_;
		setAttribute(Qt::WA_NativeWindow);
		UpdateGlassAppearance();
	}

	QScopedPointer<QCefWidget> cefWidget;

	inline void SetWidget(QCefWidget *widget_)
	{
		setWidget(widget_);
		cefWidget.reset(widget_);
	}

	inline void setTitle(const QString &title_) { title = title_; }

	void closeEvent(QCloseEvent *event) override;
	void showEvent(QShowEvent *event) override;
};
