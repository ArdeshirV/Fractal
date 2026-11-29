#pragma once
#include <QImage>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include "fractal.h"

// QML item that renders a fractal off the GUI thread.
//
// Rendering is double buffered: the worker writes into `m_back` (shared_ptr, so
// it stays alive even if the item is destroyed mid-render) and the finished
// handler swaps it into `m_front`, which is the only image paint() ever reads.
class FractalView : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int type READ type WRITE setType NOTIFY viewChanged)
    Q_PROPERTY(int maxIter READ maxIter WRITE setMaxIter NOTIFY viewChanged)
    Q_PROPERTY(int palette READ palette WRITE setPalette NOTIFY viewChanged)
    Q_PROPERTY(QString info READ info NOTIFY viewChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    explicit FractalView(QQuickItem* parent = nullptr);
    void paint(QPainter* painter) override;

    int type() const { return int(m_p.type); }
    int maxIter() const { return m_p.maxIter; }
    int palette() const { return m_p.palette; }
    bool busy() const { return m_busy; }
    QString info() const;

    void setType(int t);
    void setMaxIter(int n);
    void setPalette(int p);

    Q_INVOKABLE void panBy(double dxPixels, double dyPixels);
    Q_INVOKABLE void zoomAt(double x, double y, double factor);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void nextJulia();

signals:
    void viewChanged();
    void busyChanged();

protected:
    void geometryChange(const QRectF& n, const QRectF& o) override;

private:
    void scheduleRender();
    void renderFinished();

    Params m_p;
    QImage m_front;                      // displayed, immutable while painting
    std::shared_ptr<QImage> m_back;      // render target owned by the worker
    bool m_busy = false, m_pending = false;
    int m_julia = 0;
};
