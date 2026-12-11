#include "fractalview.h"

#include <QFutureWatcher>
#include <QPainter>
#include <QQuickWindow>
#include <QtConcurrent>

#include <algorithm>
#include <thread>

namespace {
// Allow full native resolution on 4K/HiDPI panels; only downscale for
// extreme multi-megapixel surfaces (e.g. 8K) to bound render time.
constexpr double kMaxPixels = 40.0e6;
} // namespace

FractalView::FractalView(QQuickItem* parent)
    : QQuickPaintedItem(parent), m_p(defaultParams(FractalType::Mandelbrot))
{
    setFillColor(Qt::black);
    setAntialiasing(false);
    setOpaquePainting(true);
}

void FractalView::paint(QPainter* painter)
{
    if (m_front.isNull()) return;
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter->drawImage(QRectF(0, 0, width(), height()), m_front);
}

void FractalView::geometryChange(const QRectF& n, const QRectF& o)
{
    QQuickPaintedItem::geometryChange(n, o);
    if (n.size() != o.size()) scheduleRender();
}

QString FractalView::info() const
{
    return QStringLiteral("%1   centre %2, %3   zoom %4x")
        .arg(fractalName(m_p.type))
        .arg(m_p.cx, 0, 'g', 12)
        .arg(m_p.cy, 0, 'g', 12)
        .arg(3.5 / m_p.scale, 0, 'g', 4);
}

void FractalView::setType(int t)
{
    if (t == int(m_p.type) || t < 0 || t >= kFractalTypeCount) return;
    Params n = defaultParams(FractalType(t));
    n.maxIter = m_p.maxIter;
    n.palette = m_p.palette;
    m_p = n;
    emit viewChanged();
    scheduleRender();
}

void FractalView::setMaxIter(int n)
{
    if (n == m_p.maxIter) return;
    m_p.maxIter = std::clamp(n, 1, 1000000);
    emit viewChanged();
    scheduleRender();
}

void FractalView::setPalette(int p)
{
    if (p == m_p.palette) return;
    m_p.palette = p;
    emit viewChanged();
    scheduleRender();
}

void FractalView::reset()
{
    Params n = defaultParams(m_p.type);
    n.maxIter = m_p.maxIter;
    n.palette = m_p.palette;
    n.jr = m_p.jr;
    n.ji = m_p.ji;
    m_p = n;
    emit viewChanged();
    scheduleRender();
}

void FractalView::nextJulia()
{
    static constexpr double kPresets[][2] = {
        {-0.8, 0.156}, {-0.4, 0.6}, {0.285, 0.01}, {-0.70176, -0.3842}, {-0.835, -0.2321}
    };
    m_julia = (m_julia + 1) % int(std::size(kPresets));
    m_p.jr = kPresets[m_julia][0];
    m_p.ji = kPresets[m_julia][1];
    emit viewChanged();
    scheduleRender();
}

void FractalView::panBy(double dx, double dy)
{
    if (width() < 1) return;
    m_p.cx -= dx * m_p.scale / width();
    m_p.cy += dy * m_p.scale / width();
    emit viewChanged();
    scheduleRender();
}

void FractalView::zoomAt(double x, double y, double factor)
{
    if (width() < 1 || factor <= 0) return;
    const double w = width(), h = height();
    const double px = m_p.cx + (x / w - 0.5) * m_p.scale;
    const double py = m_p.cy - (y - h / 2) * m_p.scale / w;
    m_p.scale = std::clamp(m_p.scale / factor, 1e-13, 10.0);   // double precision limit
    m_p.cx = px - (x / w - 0.5) * m_p.scale;
    m_p.cy = py + (y - h / 2) * m_p.scale / w;
    emit viewChanged();
    scheduleRender();
}

void FractalView::scheduleRender()
{
    if (width() < 1 || height() < 1) return;
    if (m_busy) { m_pending = true; return; }   // coalesce: render once more afterwards

    // Render at device resolution so HiDPI screens stay sharp.
    double pw = width(), ph = height();
    if (const QQuickWindow* win = window()) {
        const double dpr = win->devicePixelRatio();
        pw *= dpr;
        ph *= dpr;
    }

    int step = 1;
    while (pw * ph / double(step * step) > kMaxPixels) ++step;

    const int rw = std::max(1, int(pw / step));
    const int rh = std::max(1, int(ph / step));

    m_back = std::make_shared<QImage>(rw, rh, QImage::Format_RGB32);

    m_busy = true;
    emit busyChanged();

    const Params p = m_p;
    const auto back = m_back;
    // Leave one core for the GUI thread; the engine otherwise uses every core.
    const int threads = int(std::max(1u, std::thread::hardware_concurrency() - 1u));

    auto* watcher = new QFutureWatcher<void>(this);
    connect(watcher, &QFutureWatcher<void>::finished, this, [this, watcher] {
        watcher->deleteLater();
        renderFinished();
    });
    watcher->setFuture(QtConcurrent::run([p, back, rw, rh, threads] {
        renderFractal(p, rw, rh, reinterpret_cast<uint32_t*>(back->bits()), threads);
    }));
}

void FractalView::renderFinished()
{
    if (m_back) m_front = std::move(*m_back);
    m_back.reset();
    m_busy = false;
    emit busyChanged();
    update();
    if (m_pending) {
        m_pending = false;
        scheduleRender();
    }
}
