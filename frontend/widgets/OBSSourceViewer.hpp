#pragma once

#include <obs.hpp>

#include <QWidget>
#include <vector>

class OBSQTDisplay;
class QLabel;
class QPushButton;
class QStackedWidget;

class OBSSourceViewer : public QWidget {
	Q_OBJECT

public:
	explicit OBSSourceViewer(QWidget *parent = nullptr);
	~OBSSourceViewer() override;

	void SetSource(obs_source_t *source);
	void ClearSource();
	OBSSource GetSource() const;
	bool IsPinned() const;

public slots:
	void SetPinned(bool pinned);

private slots:
	void OnSourceRenamed(QString newName);
	void OnSourceDestroyed();
	void OnContextMenuRequested(const QPoint &pos);

private:
	static void OBSRender(void *data, uint32_t cx, uint32_t cy);
	static void OBSSourceRenamed(void *data, calldata_t *params);
	static void OBSSourceDestroyed(void *data, calldata_t *params);

	void UpdateHeader();
	void ReleaseCurrentSource();

	OBSWeakSourceAutoRelease weakSource;
	std::vector<OBSSignal> sigs;

	QLabel *titleLabel = nullptr;
	QPushButton *pinButton = nullptr;
	QStackedWidget *stack = nullptr;
	QLabel *emptyLabel = nullptr;
	OBSQTDisplay *display = nullptr;

	bool pinned = false;
	bool ready = false;
};
