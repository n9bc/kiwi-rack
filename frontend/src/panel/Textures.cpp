// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "Textures.h"

#include <QHash>
#include <QMutex>
#include <QPainter>
#include <QPainterPath>
#include <QtConcurrent/QtConcurrentMap>
#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>

namespace panel::textures {

float smooth(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}

namespace {

using Shade = std::function<QVector4D(float, float)>;

/// An RGBA picture from a shade function of u (left to right) and v (top to bottom), each 0...1.
QImage shaded(int w, int h, const Shade &f)
{
    QImage img(w, h, QImage::Format_RGBA8888);
    for (int y = 0; y < h; ++y) {
        uchar *row = img.scanLine(y);
        for (int x = 0; x < w; ++x) {
            QVector4D c = f((x + 0.5f) / w, (y + 0.5f) / h);
            for (int i = 0; i < 4; ++i) row[x * 4 + i] = uchar(std::clamp(c[i], 0.f, 1.f) * 255 + 0.5f);
        }
    }
    return img;
}

QVector4D rgba(float r, float g, float b, float a = 1) { return {r, g, b, a}; }
float sq(float x) { return x * x; }

// MARK: Brushed black aluminium (PanelFinish)

struct RGB { float r, g, b; };
constexpr RGB groundLow{0x14, 0x15, 0x18}, groundHigh{0x1E, 0x1F, 0x22}, hairLow{0x2A, 0x2B, 0x2F},
    hairHigh{0x35, 0x36, 0x3A};
RGB mix(RGB a, RGB b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

QImage brushedPixels(int w, int h, quint64 seed)
{
    QImage img(w, h, QImage::Format_RGBA8888);
    SplitMix rng(seed);
    float shade = rng.unit();
    std::vector<float> line(w);
    for (int y = 0; y < h; ++y) {
        shade = std::clamp(shade + (rng.unit() - 0.5f) * 0.35f, 0.f, 1.f);
        const RGB ground = mix(groundLow, groundHigh, std::clamp(shade + (rng.unit() - 0.5f) * 0.2f, 0.f, 1.f));
        std::fill(line.begin(), line.end(), 0.f);
        if (rng.unit() < 0.55f) {
            const int n = 1 + int(rng.unit() * 3);
            for (int s = 0; s < n; ++s) {
                const int len = int(float(w) * (0.15f + 0.7f * rng.unit()));
                const int start = int(rng.unit() * float(w)) - len / 3;
                const float peak = 0.4f + 0.6f * rng.unit();
                for (int i = 0; i < len; ++i) {
                    const int x = start + i;
                    if (x < 0 || x >= w) continue;
                    line[x] = std::max(line[x], peak * std::sin(float(i) / len * float(M_PI)));
                }
            }
        }
        uchar *row = img.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const float t = line[x];
            const RGB hair = mix(hairLow, hairHigh, t);
            const float k = t > 0.12f ? 1 : t / 0.12f;
            const float grain = (rng.unit() - 0.5f) * 1.6f;
            row[x * 4] = uchar(std::clamp(ground.r + (hair.r - ground.r) * k + grain, groundLow.r, hairHigh.r));
            row[x * 4 + 1] = uchar(std::clamp(ground.g + (hair.g - ground.g) * k + grain, groundLow.g, hairHigh.g));
            row[x * 4 + 2] = uchar(std::clamp(ground.b + (hair.b - ground.b) * k + grain, groundLow.b, hairHigh.b));
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

// MARK: Powder-coat grain (PanelGrain)

std::vector<float> grainHeights(int n = 512, quint64 seed = 0x990)
{
    SplitMix rng(seed);
    std::vector<float> h(size_t(n) * n);
    for (auto &v : h) v = rng.unit();
    for (int pass = 0; pass < 2; ++pass) {
        for (auto [sx, sy] : {std::pair{1, 0}, std::pair{0, 1}}) {
            const auto src = h;
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x) {
                    float sum = 0;
                    for (int o = -2; o <= 2; ++o) sum += src[((y + o * sy + n) % n) * n + (x + o * sx + n) % n];
                    h[y * n + x] = sum / 5;
                }
        }
    }
    const auto [lo, hi] = std::minmax_element(h.begin(), h.end());
    const float l = *lo, r = std::max(*hi - *lo, 1e-6f);
    for (auto &v : h) v = (v - l) / r;
    return h;
}

QImage grainNormals()
{
    const int n = 512;
    const auto h = grainHeights();
    const float depth = 1.2f;
    QImage img(n, n, QImage::Format_RGBA8888);
    for (int y = 0; y < n; ++y) {
        uchar *row = img.scanLine(y);
        for (int x = 0; x < n; ++x) {
            const float dx = h[y * n + (x + 1) % n] - h[y * n + (x + n - 1) % n];
            const float dy = h[((y + 1) % n) * n + x] - h[((y + n - 1) % n) * n + x];
            QVector3D v = QVector3D(-dx * depth, dy * depth, 1).normalized() * 0.5f + QVector3D(0.5f, 0.5f, 0.5f);
            row[x * 4] = uchar(v.x() * 255);
            row[x * 4 + 1] = uchar(v.y() * 255);
            row[x * 4 + 2] = uchar(v.z() * 255);
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

QImage grainPaint(float speckle = 0.6f)
{
    const int n = 512;
    const auto h = grainHeights();
    QImage img(n, n, QImage::Format_RGBA8888);
    for (int y = 0; y < n; ++y) {
        uchar *row = img.scanLine(y);
        for (int x = 0; x < n; ++x) {
            const uchar v = uchar(std::clamp(1 - speckle * (1 - h[y * n + x]), 0.f, 1.f) * 255 + 0.5f);
            row[x * 4] = row[x * 4 + 1] = row[x * 4 + 2] = v;
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

// MARK: Spun metal (PanelStyle.spunTexture)

QImage spun()
{
    const int n = 512;
    SplitMix rng(0x5EED);
    std::vector<float> ring(n);
    for (auto &r : ring) r = 0.45f + 0.55f * rng.unit();
    QImage img(n, n, QImage::Format_RGBA8888);
    for (int y = 0; y < n; ++y) {
        uchar *row = img.scanLine(y);
        for (int x = 0; x < n; ++x) {
            const float dx = float(x - n / 2), dy = float(y - n / 2);
            const int r = std::min(int(std::sqrt(dx * dx + dy * dy) * 2), n - 1);
            const uchar v = uchar(std::min(255.f, ring[r] * 200 + 20 * rng.unit()));
            row[x * 4] = row[x * 4 + 1] = row[x * 4 + 2] = v;
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

// MARK: Chrome (PanelChrome)

QImage turned()
{
    SplitMix rng(0x71);
    std::vector<float> rings(400);
    for (auto &r : rings) r = rng.unit();
    return shaded(512, 512, [&](float u, float v) {
        const float x = u - 0.5f, y = 0.5f - v, r = std::sqrt(x * x + y * y) * 2, a = std::atan2(y, x);
        const float lobe = std::pow(std::abs(std::cos(a - 2.2f)), 5.f), cross = std::pow(std::abs(std::cos(a - 0.75f)), 14.f);
        float l = 0.40f + 0.70f * lobe + 0.32f * cross;
        l *= std::cos(a - 2.2f) > 0 ? 1 : 0.72f;
        l += (rings[std::min(int(r * 300), 399)] - 0.5f) * 0.10f;
        return rgba(l * 0.97f, l * 0.985f, l);
    });
}

QImage bar()
{
    return shaded(256, 64, [](float u, float v) {
        float l = 0.48f + 0.6f * std::exp(-sq((u - 0.3f) / 0.13f)) + 0.25f * std::exp(-sq((u - 0.86f) / 0.07f));
        l -= 0.25f * std::exp(-sq((u - 0.6f) / 0.1f));
        l *= 1.06f - 0.3f * v;
        return rgba(l * 0.97f, l * 0.985f, l);
    });
}

QImage room()
{
    SplitMix rng(0xC4);
    struct Spot { float at, width, gain; };
    std::vector<Spot> spots;
    for (int i = 0; i < 16; ++i) {
        const float a = rng.unit(), b = 0.02f + 0.06f * rng.unit(), c = rng.unit() - 0.5f;
        spots.push_back({a, b, c});
    }
    return shaded(1024, 64, [&](float u, float v) {
        float l = 0.74f;
        for (const auto &s : spots) l += s.gain * 0.5f * std::exp(-sq((u - s.at) / s.width));
        l *= 1.12f - 0.35f * smooth(0.55f, 0.8f, v) + 0.15f * smooth(0.85f, 1, v);
        return rgba(l * 0.96f, l * 0.98f, l * 1.01f);
    });
}

QImage keyFace()
{
    return shaded(64, 128, [](float u, float v) {
        float l = 0.10f - 0.075f * smooth(0.05f, 0.85f, v);
        l += 0.30f * std::exp(-sq((v - 0.07f) / 0.035f)) + 0.04f * std::exp(-sq((v - 0.97f) / 0.02f));
        l *= 0.72f + 0.28f * smooth(0, 0.07f, u) * smooth(0, 0.07f, 1 - u);
        return rgba(l, l, l * 1.02f);
    });
}

QImage lensImage(QVector3D c)
{
    return shaded(128, 128, [&](float u, float v) {
        const float x = u - 0.5f, y = v - 0.5f, r = std::sqrt(x * x + y * y) * 2;
        const float glint = std::exp(-(sq((x + 0.14f) / 0.07f) + sq((y + 0.17f) / 0.05f)));
        const QVector3D rgb = c * (0.13f * (1 - 0.5f * r))
            + QVector3D(1, 1, 1) * (0.6f * glint + 0.06f * smooth(0.5f, 0.95f, r) * smooth(0, 0.4f, y));
        return QVector4D(rgb, 1 - smooth(0.92f, 1, r));
    });
}

QImage glowImage(QVector3D c)
{
    return shaded(256, 256, [&](float u, float v) {
        const float x = u - 0.5f, y = v - 0.5f, r = std::sqrt(x * x + y * y) * 2;
        const float core = 1 - smooth(0, 0.2f, r), lens = 1 - smooth(0.22f, 0.26f, r);
        const float halo = 0.55f * std::pow(std::max(0.f, 1 - r), 2.6f);
        const QVector3D rgb = c + (QVector3D(1, 1, 1) - c) * (0.75f * core * core);
        return QVector4D(rgb, std::max(lens, halo));
    });
}

/// Three box blurs of the alpha channel: near enough a Gaussian.
void blurAlpha(QImage &img, int radius)
{
    if (radius < 1) return;
    const int w = img.width(), h = img.height();
    std::vector<float> a(size_t(w) * h), t(a.size());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) a[y * w + x] = img.constScanLine(y)[x * 4 + 3];
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {
            float sum = 0;
            for (int x = -radius; x <= radius; ++x) sum += a[y * w + std::clamp(x, 0, w - 1)];
            for (int x = 0; x < w; ++x) {
                t[y * w + x] = sum / (2 * radius + 1);
                sum += a[y * w + std::clamp(x + radius + 1, 0, w - 1)] - a[y * w + std::clamp(x - radius, 0, w - 1)];
            }
        }
        for (int x = 0; x < w; ++x) {
            float sum = 0;
            for (int y = -radius; y <= radius; ++y) sum += t[std::clamp(y, 0, h - 1) * w + x];
            for (int y = 0; y < h; ++y) {
                a[y * w + x] = sum / (2 * radius + 1);
                sum += t[std::clamp(y + radius + 1, 0, h - 1) * w + x] - t[std::clamp(y - radius, 0, h - 1) * w + x];
            }
        }
    }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) img.scanLine(y)[x * 4 + 3] = uchar(std::clamp(a[y * w + x], 0.f, 255.f));
}

QImage shadowImage(float w, float h, float blur, bool round)
{
    const float W = w + 4 * blur, H = h + 4 * blur, k = 128 / std::min(W, H);
    const int sw = std::min(int(W * k), 1600), sh = int(H * k);
    QImage img(std::max(sw, 4), std::max(sh, 4), QImage::Format_RGBA8888);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        const float kx = float(img.width()) / W;
        QRectF r(2 * blur * kx, 2 * blur * kx, w * kx, h * kx);
        const qreal corner = round ? std::min(r.width(), r.height()) / 2 : std::min(r.width(), r.height()) * 0.1;
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        p.drawRoundedRect(r, corner, corner);
    }
    // CoreGraphics' blur is a radius about twice the Gaussian's sigma; a box of sigma*1.7 thrice is close.
    blurAlpha(img, std::max(1, int(blur * float(img.width()) / W * 0.85f)));
    return img;
}

// MARK: Walnut (PanelWalnut)

struct Noise {
    std::vector<float> v;
    explicit Noise(quint64 seed) : v(256 * 256)
    {
        SplitMix rng(seed);
        for (auto &x : v) x = rng.unit();
    }
    float at(float x, float y) const
    {
        const float fx = std::floor(x), fy = std::floor(y);
        const int x0 = int(fx) & 255, y0 = int(fy) & 255, x1 = (x0 + 1) & 255, y1 = (y0 + 1) & 255;
        float u = x - fx, w = y - fy;
        u = u * u * (3 - 2 * u);
        w = w * w * (3 - 2 * w);
        const float a = v[y0 * 256 + x0], b = v[y0 * 256 + x1], c = v[y1 * 256 + x0], d = v[y1 * 256 + x1];
        return (a + (b - a) * u) * (1 - w) + (c + (d - c) * u) * w;
    }
};

QImage walnut()
{
    const int w = 4096, h = 1136;
    const Noise slow(0x5000), fine(0x5001), pores(0x5002);
    const QVector3D dark(58, 33, 19), mid(122, 78, 45), pale(170, 120, 76);
    QImage img(w, h, QImage::Format_RGBA8888);
    std::vector<int> rows(h);
    std::iota(rows.begin(), rows.end(), 0);
    QtConcurrent::blockingMap(rows, [&](int y) {
        const float v = float(y) / h;
        uchar *row = img.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const float u = float(x) / h;
            const float s = v + (slow.at(u * 0.45f, v * 1.2f) - 0.5f) * 0.34f + (slow.at(u * 1.7f + 50, v * 3) - 0.5f) * 0.06f;
            const float g = s * 6.5f + slow.at(30, s * 7) * 1.8f;
            const float k = g - std::floor(g);
            const float band = k * k * (1 - smooth(0.82f, 1, k)) * 1.3f * (0.35f + slow.at(u * 0.5f + 70, s * 9));
            const float f = fine.at(u * 0.8f, s * 22) * 0.36f + fine.at(u * 1.6f + 31, s * 61) * 0.26f
                + fine.at(u * 3.1f + 77, s * 150) * 0.22f + fine.at(u * 7 + 12, v * 330) * 0.16f;
            float t = 0.5f + (f - 0.5f) * 1.15f - band * 0.36f + (slow.at(u * 0.6f + 100, v * 0.9f + 100) - 0.5f) * 0.3f;
            t = std::clamp(t, 0.f, 1.f);
            QVector3D c = t < 0.5f ? dark + (mid - dark) * (t * 2) : mid + (pale - mid) * (t * 2 - 1);
            const float q = pores.at(u * 17, v * 285) * 0.75f + pores.at(u * 46 + 9, v * 285) * 0.25f;
            c *= 1 - 0.34f * smooth(0.74f - band * 0.1f, 0.9f, q);
            c.setX(c.x() + band * 9);
            const float X = u * float(h) / float(w);
            const float sheen = std::exp(-sq((v - 0.3f - (X - 0.5f) * 0.22f) / 0.26f))
                * (0.6f + 0.4f * std::exp(-sq((X - 0.4f) / 0.3f)));
            const float rim = std::min(std::min(X * float(w) / h, (1 - X) * float(w) / h), std::min(v * 0.7f, (1 - v) * 1.4f));
            const float l = (1.0f + 0.42f * sheen) * (0.5f + 0.5f * smooth(0, 0.07f, rim));
            c = c * l + QVector3D(1, 1, 1) * (10 * sheen * (0.6f + 0.8f * f));
            for (int i = 0; i < 3; ++i) row[x * 4 + i] = uchar(std::clamp(c[i], 0.f, 255.f));
            row[x * 4 + 3] = 255;
        }
    });
    return img;
}

QImage walnutChrome()
{
    const float stops[][2] = {{0, 0.98f}, {0.3f, 0.72f}, {0.52f, 0.86f}, {0.6f, 0.34f}, {0.75f, 0.6f}, {1, 0.9f}};
    // CoreGraphics draws its gradient from the bottom (y = h) to the top: the first stop is the foot.
    return shaded(64, 256, [&](float, float v) {
        const float t = 1 - v;
        float l = stops[5][1];
        for (int i = 0; i < 5; ++i)
            if (t <= stops[i + 1][0]) {
                const float f = (t - stops[i][0]) / (stops[i + 1][0] - stops[i][0]);
                l = stops[i][1] + (stops[i + 1][1] - stops[i][1]) * f;
                break;
            }
        return rgba(l * 0.98f, l * 0.99f, l);
    });
}

// MARK: The compact face (PanelCompact)

QImage compactFront()
{
    const int w = 2048, h = 650;
    const QImage px = brushedPixels(w, h, 0xD00D);
    return shaded(w, h, [&](float u, float v) {
        const uchar *o = px.constScanLine(std::min(int(v * h), h - 1)) + std::min(int(u * w), w - 1) * 4;
        const QVector3D c(o[0] / 255.f, o[1] / 255.f, o[2] / 255.f);
        float l = 0.75f + 0.5f * std::exp(-v * 5);
        l += 0.9f * std::exp(-(sq((u - 0.95f) / 0.16f) + sq((v - 0.3f) / 0.5f)));
        l += 0.55f * std::exp(-sq((u - 0.46f - (v - 0.5f) * 0.2f) / 0.13f));
        l *= 1 - 0.35f * smooth(0.7f, 1, v);
        return QVector4D(c * l, 1);
    });
}

QImage compactLid()
{
    SplitMix rng(0x11D);
    std::vector<float> rows(160), cols(1500);
    for (auto &r : rows) r = rng.unit();
    for (auto &c : cols) c = rng.unit();
    return shaded(1500, 160, [&](float u, float v) {
        float l = 0.50f - 0.16f * (1 - v);
        l += 0.10f * std::exp(-sq((u - 0.35f) / 0.16f)) - 0.08f * std::exp(-sq((u - 0.66f) / 0.10f));
        l += (rows[std::min(int(v * 160), 159)] - 0.5f) * 0.05f + (cols[std::min(int(u * 1500), 1499)] - 0.5f) * 0.03f;
        const float edge = std::min(u, 1 - u);
        l *= 0.45f + 0.55f * smooth(0, 0.07f, edge);
        l += 0.3f * smooth(0.86f, 0.98f, v) * smooth(0.01f, 0.05f, edge);
        return rgba(l * 0.95f, l * 0.955f, l);
    });
}

QImage compactKeyTop()
{
    return shaded(256, 256, [](float u, float v) {
        const float x = u - 0.5f, y = v - 0.5f, r = std::sqrt(x * x + y * y) * 2;
        float l = 1.05f - 0.45f * v;
        l *= 1 - 0.45f * smooth(0.74f, 0.84f, r) * (1 - smooth(0.84f, 0.95f, r));
        const float glint = 0.34f * std::exp(-(sq((x + 0.1f) / 0.2f) + sq((y + 0.2f) / 0.1f)));
        return QVector4D(QVector3D(0.06f, 0.34f, 0.88f) * l + QVector3D(0.7f, 0.85f, 1) * glint, 1);
    });
}

QImage blasted()
{
    const int n = 1024;
    SplitMix rng(0xB1A5);
    std::vector<float> grit(size_t(n) * n);
    for (auto &g : grit) g = rng.unit();
    return shaded(n, n, [&](float u, float v) {
        const float g = grit[std::min(int(v * n), n - 1) * n + std::min(int(u * n), n - 1)];
        float l = 0.60f - 0.16f * v + 0.05f * (0.5f - u);
        l += (g - 0.5f) * 0.12f + (g > 0.985f ? 0.35f : 0);
        return rgba(l * 0.985f, l * 0.98f, l);
    });
}

QImage plate()
{
    SplitMix rng(0x9A);
    std::vector<float> rows(128);
    for (auto &r : rows) r = rng.unit();
    return shaded(512, 128, [&](float u, float v) {
        const float l = 0.80f + 0.12f * std::exp(-sq((u - 0.3f - v * 0.15f) / 0.25f)) - 0.10f * v
            + (rows[std::min(int(v * 128), 127)] - 0.5f) * 0.07f;
        return rgba(l * 0.985f, l * 0.99f, l);
    });
}

QImage screenGlowImage(QVector3D c, float w, float h, float s)
{
    const float W = w + 2 * s, H = h + 2 * s;
    return shaded(512, int(512 * H / W), [&](float u, float v) {
        const float x = std::max(std::abs(u - 0.5f) * W - w / 2, 0.f), y = std::max(std::abs(v - 0.5f) * H - h / 2, 0.f);
        const float d = std::min(std::sqrt(x * x + y * y) / s, 1.f);
        return QVector4D(c, 0.5f * std::pow(1 - d, 3.f));
    });
}

QImage shelf()
{
    return shaded(512, 64, [](float u, float v) {
        const float l = 0.03f + 0.22f * v * (1 - sq(std::abs(u - 0.5f) * 1.7f));
        return rgba(l, l, l * 1.05f, smooth(0, 0.3f, v));
    });
}

QVector3D vec(const QStringList &p, int at) { return {p[at].toFloat(), p[at + 1].toFloat(), p[at + 2].toFloat()}; }

QImage make(const QString &name)
{
    const QStringList p = name.split(':');
    const QString &n = p[0];
    if (n == "brushed") return brushedPixels(2048, 1024, 0xB2054ED);
    if (n == "grainNormal") return grainNormals();
    if (n == "grainPaint") return grainPaint();
    if (n == "spun") return spun();
    if (n == "turned") return turned();
    if (n == "bar") return bar();
    if (n == "room") return room();
    if (n == "keyFace") return keyFace();
    if (n == "walnut") return walnut();
    if (n == "walnutChrome") return walnutChrome();
    if (n == "compactFront") return compactFront();
    if (n == "compactLid") return compactLid();
    if (n == "compactKeyTop") return compactKeyTop();
    if (n == "blasted") return blasted();
    if (n == "plate") return plate();
    if (n == "shelf") return shelf();
    if (n == "lens") return lensImage(vec(p, 1));
    if (n == "glow") return glowImage(vec(p, 1));
    if (n == "shadow") return shadowImage(p[1].toFloat(), p[2].toFloat(), p[3].toFloat(), p[4] == "1");
    if (n == "screenGlow") return screenGlowImage(vec(p, 1), p[4].toFloat(), p[5].toFloat(), p[6].toFloat());
    QImage blank(4, 4, QImage::Format_RGBA8888);
    blank.fill(Qt::white);
    return blank;
}

} // namespace

const QImage &image(const QString &name)
{
    static QHash<QString, QImage> cache;
    static QMutex lock;
    QMutexLocker hold(&lock);
    auto it = cache.find(name);
    if (it == cache.end()) it = cache.insert(name, make(name));
    return *it;
}

static QString v3(QVector3D c) { return QStringLiteral("%1:%2:%3").arg(c.x()).arg(c.y()).arg(c.z()); }
QString lens(QVector3D c) { return "lens:" + v3(c); }
QString glow(QVector3D c) { return "glow:" + v3(c); }
QString shadow(float w, float h, float blur, bool round)
{
    // Rounded to a tenth of a millimetre, so keys of one size share a picture.
    auto r = [](float v) { return QString::number(std::round(v * 10000) / 10000); };
    return QStringLiteral("shadow:%1:%2:%3:%4").arg(r(w), r(h), r(blur)).arg(round ? 1 : 0);
}
QString screenGlow(QVector3D c, float w, float h, float spread)
{
    return QStringLiteral("screenGlow:%1:%2:%3:%4").arg(v3(c)).arg(w).arg(h).arg(spread);
}

QImage studio()
{
    const int w = 512, h = 256;
    QImage img(w, h, QImage::Format_RGBA8888);
    QPainter p(&img);
    // The Swift picture is drawn with y up: the bright end of the gradient (0.95) is at the top.
    QLinearGradient g(0, 0, 0, h);
    g.setColorAt(0, QColor::fromRgbF(0.95f, 0.95f, 0.95f));
    g.setColorAt(0.45, QColor::fromRgbF(0.3f, 0.3f, 0.3f));
    g.setColorAt(1, QColor::fromRgbF(0.03f, 0.03f, 0.03f));
    p.fillRect(img.rect(), g);
    p.fillRect(QRect(180, h - 230, 150, 30), Qt::white);
    p.fillRect(QRect(60, h - 200, 40, 60), Qt::white);
    return img;
}

} // namespace panel::textures
