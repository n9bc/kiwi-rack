// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "Mesh.h"

#include <QtMath>
#include <algorithm>
#include <cmath>

namespace panel {

void Mesh::append(const Mesh &m, const QMatrix4x4 &t)
{
    const quint32 base = quint32(pos.size());
    const QMatrix3x3 nm = t.normalMatrix();
    pos.reserve(pos.size() + m.pos.size());
    for (const auto &p : m.pos) pos.push_back(t.map(p));
    for (const auto &n : m.nor) {
        QVector3D r(nm(0, 0) * n.x() + nm(0, 1) * n.y() + nm(0, 2) * n.z(),
                    nm(1, 0) * n.x() + nm(1, 1) * n.y() + nm(1, 2) * n.z(),
                    nm(2, 0) * n.x() + nm(2, 1) * n.y() + nm(2, 2) * n.z());
        nor.push_back(r.normalized());
    }
    uv.insert(uv.end(), m.uv.begin(), m.uv.end());
    for (auto i : m.idx) idx.push_back(base + i);
}

void Mesh::bounds(QVector3D &lo, QVector3D &hi) const
{
    lo = QVector3D(1e9f, 1e9f, 1e9f);
    hi = -lo;
    for (const auto &p : pos) {
        lo = QVector3D(std::min(lo.x(), p.x()), std::min(lo.y(), p.y()), std::min(lo.z(), p.z()));
        hi = QVector3D(std::max(hi.x(), p.x()), std::max(hi.y(), p.y()), std::max(hi.z(), p.z()));
    }
}

QMatrix4x4 pivotAt(float x, float y, float z)
{
    QMatrix4x4 m;
    m.translate(x, y, z);
    m.rotate(90, 1, 0, 0);
    return m;
}

namespace mesh {

namespace {
void quad(Mesh &m, quint32 a, quint32 b, quint32 c, quint32 d)
{
    m.idx.insert(m.idx.end(), {a, b, c, a, c, d});
}

/// Sample coordinates across one axis of a rounded box: dense in the rounded edges.
std::vector<float> axisSamples(float half, float r, int k)
{
    if (r <= 0) return {-half, half};
    std::vector<float> v;
    for (int i = k; i >= 0; --i) v.push_back(-(half - r) - r * std::tan(float(i) / k * float(M_PI) / 4));
    for (int i = 0; i <= k; ++i) v.push_back((half - r) + r * std::tan(float(i) / k * float(M_PI) / 4));
    return v;
}
} // namespace

Mesh box(float w, float h, float d, float corner)
{
    Mesh m;
    const QVector3D H(w / 2, h / 2, d / 2);
    const float r = std::clamp(corner, 0.f, std::min({w, h, d}) / 2 * 0.999f);
    const int k = r > 0 ? 4 : 1;
    const QVector3D in(H.x() - r, H.y() - r, H.z() - r);
    // Faces: normal axis n, then the two in-plane axes (u, v) with u x v = n.
    struct F { int n; float s; int u, v; };
    const F faces[] = {{2, 1, 0, 1}, {2, -1, 1, 0}, {0, 1, 1, 2}, {0, -1, 2, 1}, {1, 1, 2, 0}, {1, -1, 0, 2}};
    for (const auto &f : faces) {
        const auto us = axisSamples(H[f.u], r, k), vs = axisSamples(H[f.v], r, k);
        const quint32 base = quint32(m.pos.size());
        for (float v : vs) {
            for (float u : us) {
                QVector3D p;
                p[f.n] = f.s * H[f.n];
                p[f.u] = u;
                p[f.v] = v;
                QVector3D c(std::clamp(p.x(), -in.x(), in.x()), std::clamp(p.y(), -in.y(), in.y()),
                            std::clamp(p.z(), -in.z(), in.z()));
                QVector3D n = p - c;
                if (r <= 0 || n.lengthSquared() < 1e-14f) {
                    n = QVector3D();
                    n[f.n] = f.s;
                    m.pos.push_back(p);
                } else {
                    n.normalize();
                    m.pos.push_back(c + n * r);
                }
                m.nor.push_back(n);
                float tu = (u + H[f.u]) / (2 * H[f.u]), tv = (v + H[f.v]) / (2 * H[f.v]);
                // Front and back faces read the picture upright, left to right.
                if (f.n == 2) m.uv.push_back(f.s > 0 ? QVector2D(tu, 1 - tv) : QVector2D(1 - tv, 1 - tu));
                else m.uv.push_back(QVector2D(tu, 1 - tv));
            }
        }
        const quint32 nu = quint32(us.size());
        for (quint32 j = 0; j + 1 < vs.size(); ++j)
            for (quint32 i = 0; i + 1 < nu; ++i) {
                const quint32 a = base + j * nu + i;
                quad(m, a, a + 1, a + nu + 1, a + nu);
            }
    }
    return m;
}

Mesh cylinder(float height, float radius, int sides)
{
    Mesh m;
    const float y0 = -height / 2, y1 = height / 2;
    for (int s = 0; s <= sides; ++s) {
        const float a = float(s) / sides * 2 * float(M_PI), c = std::cos(a), q = std::sin(a);
        for (float y : {y0, y1}) {
            m.pos.push_back({radius * c, y, radius * q});
            m.nor.push_back({c, 0, q});
            m.uv.push_back({float(s) / sides, y == y0 ? 1.f : 0.f});
        }
    }
    for (quint32 s = 0; s < quint32(sides); ++s) {
        const quint32 k = s * 2;
        m.idx.insert(m.idx.end(), {k, k + 1, k + 2, k + 2, k + 1, k + 3});
    }
    for (int cap = 0; cap < 2; ++cap) {
        const float y = cap ? y1 : y0, ny = cap ? 1 : -1;
        const quint32 c = quint32(m.pos.size());
        m.pos.push_back({0, y, 0});
        m.nor.push_back({0, ny, 0});
        m.uv.push_back({0.5f, 0.5f});
        for (int s = 0; s <= sides; ++s) {
            const float a = float(s) / sides * 2 * float(M_PI), x = std::cos(a), z = std::sin(a);
            m.pos.push_back({radius * x, y, radius * z});
            m.nor.push_back({0, ny, 0});
            m.uv.push_back({0.5f + x / 2, 0.5f + z / 2});
        }
        for (quint32 s = 0; s < quint32(sides); ++s) {
            if (cap) m.idx.insert(m.idx.end(), {c, c + 2 + s, c + 1 + s});
            else m.idx.insert(m.idx.end(), {c, c + 1 + s, c + 2 + s});
        }
    }
    return m;
}

Mesh sphere(float radius, int rings, int sides)
{
    Mesh m;
    for (int i = 0; i <= rings; ++i) {
        const float t = float(i) / rings * float(M_PI);
        for (int s = 0; s <= sides; ++s) {
            const float a = float(s) / sides * 2 * float(M_PI);
            const QVector3D n(std::sin(t) * std::cos(a), std::cos(t), std::sin(t) * std::sin(a));
            m.pos.push_back(n * radius);
            m.nor.push_back(n);
            m.uv.push_back({float(s) / sides, float(i) / rings});
        }
    }
    const quint32 w = quint32(sides + 1);
    for (quint32 i = 0; i < quint32(rings); ++i)
        for (quint32 s = 0; s < quint32(sides); ++s) {
            const quint32 a = i * w + s, b = a + w;
            m.idx.insert(m.idx.end(), {a, a + 1, b, b, a + 1, b + 1});
        }
    return m;
}

Mesh plane(float w, float h)
{
    Mesh m;
    m.pos = {{-w / 2, -h / 2, 0}, {w / 2, -h / 2, 0}, {w / 2, h / 2, 0}, {-w / 2, h / 2, 0}};
    m.nor.assign(4, {0, 0, 1});
    m.uv = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    m.idx = {0, 1, 2, 0, 2, 3};
    return m;
}

Mesh planeXZ(float w, float d)
{
    Mesh m;
    m.pos = {{-w / 2, 0, d / 2}, {w / 2, 0, d / 2}, {w / 2, 0, -d / 2}, {-w / 2, 0, -d / 2}};
    m.nor.assign(4, {0, 1, 0});
    m.uv = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    m.idx = {0, 1, 2, 0, 2, 3};
    return m;
}

Mesh boxes(const std::vector<PanelBox> &bs)
{
    Mesh m;
    m.pos.reserve(bs.size() * 24);
    for (const auto &b : bs) {
        const QVector3D ax[3] = {b.x * b.h.x(), b.y * b.h.y(), b.z * b.h.z()};
        const int order[3][3] = {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}};
        for (const auto &o : order) {
            for (float sgn : {1.f, -1.f}) {
                const QVector3D N = ax[o[0]] * sgn, U = sgn > 0 ? ax[o[1]] : ax[o[2]], V = sgn > 0 ? ax[o[2]] : ax[o[1]];
                const quint32 base = quint32(m.pos.size());
                const QVector3D nn = N.normalized();
                const float su[4] = {-1, 1, 1, -1}, sv[4] = {-1, -1, 1, 1};
                for (int i = 0; i < 4; ++i) {
                    m.pos.push_back(b.c + N + U * su[i] + V * sv[i]);
                    m.nor.push_back(nn);
                    m.uv.push_back({(su[i] + 1) / 2, (1 - sv[i]) / 2});
                }
                m.idx.insert(m.idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
            }
        }
    }
    return m;
}

Mesh lathe(const std::vector<QVector2D> &profile, float radius, int sides)
{
    Mesh m;
    std::vector<QVector2D> bands;
    for (size_t i = 0; i + 1 < profile.size(); ++i) {
        QVector2D d = (profile[i + 1] - profile[i]).normalized();
        bands.push_back({d.y(), -d.x()});
    }
    auto normal = [&](int band, int other) {
        if (other < 0 || other >= int(bands.size()) || QVector2D::dotProduct(bands[band], bands[other]) <= 0.64f)
            return bands[band];
        return (bands[band] + bands[other]).normalized();
    };
    for (int i = 0; i < int(bands.size()); ++i) {
        const quint32 base = quint32(m.pos.size());
        for (int s = 0; s <= sides; ++s) {
            const float a = float(s) / sides * 2 * float(M_PI), c = std::cos(a), q = std::sin(a);
            const std::pair<QVector2D, QVector2D> pts[2] = {{profile[i], normal(i, i - 1)}, {profile[i + 1], normal(i, i + 1)}};
            for (const auto &[pt, n] : pts) {
                m.pos.push_back({pt.x() * c, pt.y(), pt.x() * q});
                m.nor.push_back(QVector3D(n.x() * c, n.y(), n.x() * q).normalized());
                m.uv.push_back({0.5f + pt.x() * c / radius / 2, 0.5f - pt.x() * q / radius / 2});
            }
        }
        for (quint32 s = 0; s < quint32(sides); ++s) {
            const quint32 k = base + s * 2;
            m.idx.insert(m.idx.end(), {k, k + 1, k + 2, k + 2, k + 1, k + 3});
        }
    }
    return m;
}

Mesh arch(float w, float z0, float z1, float base, float top, float bulge)
{
    Mesh m;
    const float edge = w * 0.1f;
    const int n = 8;
    std::vector<std::pair<QVector2D, QVector2D>> line;
    line.push_back({{-w / 2, base}, {-1, 0}});
    for (int i = 0; i <= n; ++i) {
        const float a = float(i) / n * float(M_PI) / 2;
        line.push_back({{-w / 2 + edge * (1 - std::cos(a)), top - bulge - edge * (1 - std::sin(a))}, {-std::cos(a), std::sin(a)}});
    }
    for (int i = 1; i < n; ++i) {
        const float x = -w / 2 + edge + (w - 2 * edge) * float(i) / n, k = x / (w / 2 - edge);
        line.push_back({{x, top - bulge * k * k}, QVector2D(2 * bulge * k / (w / 2 - edge), 1).normalized()});
    }
    for (int i = 0; i <= n; ++i) {
        const float a = float(n - i) / n * float(M_PI) / 2;
        line.push_back({{w / 2 - edge * (1 - std::cos(a)), top - bulge - edge * (1 - std::sin(a))}, {std::cos(a), std::sin(a)}});
    }
    line.push_back({{w / 2, base}, {1, 0}});
    for (auto [z, v] : {std::pair{z0, 1.f}, std::pair{z1, 0.f}}) {
        for (const auto &l : line) {
            m.pos.push_back({l.first.x(), l.first.y(), z});
            m.nor.push_back({l.second.x(), l.second.y(), 0});
            m.uv.push_back({0.5f + l.first.x() / w, 1 - v});
        }
    }
    const quint32 M = quint32(line.size());
    for (quint32 i = 0; i + 1 < M; ++i) m.idx.insert(m.idx.end(), {i, i + 1, M + i, M + i, i + 1, M + i + 1});
    for (auto [z, s] : {std::pair{z0, 1.f}, std::pair{z1, -1.f}}) {
        const quint32 b = quint32(m.pos.size());
        m.pos.push_back({0, base, z});
        m.nor.push_back({0, 0, s});
        m.uv.push_back({0.5f, 0.5f});
        for (const auto &l : line) {
            m.pos.push_back({l.first.x(), l.first.y(), z});
            m.nor.push_back({0, 0, s});
            m.uv.push_back({0.5f + l.first.x() / w, 0.5f});
        }
        for (quint32 i = 1; i < M; ++i) {
            if (s > 0) m.idx.insert(m.idx.end(), {b, b + i + 1, b + i});
            else m.idx.insert(m.idx.end(), {b, b + i, b + i + 1});
        }
    }
    return m;
}

Mesh frame(float w, float h, float t, float z)
{
    Mesh m;
    const int n = 14;
    const QVector2D outs[4] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
    for (int side = 0; side < 4; ++side) {
        const QVector2D out = outs[side];
        const quint32 base = quint32(m.pos.size());
        for (int i = 0; i <= n; ++i) {
            const float a = float(i) / n * float(M_PI), d = t / 2 * (1 - std::cos(a)), up = z * std::sin(a);
            const float x = w / 2 - d, y = h / 2 - d;
            const QVector2D ends[4][2] = {{{-x, y}, {x, y}}, {{x, y}, {x, -y}}, {{x, -y}, {-x, -y}}, {{-x, -y}, {-x, y}}};
            const QVector2D flat = QVector2D(std::cos(a) / (t / 2), std::sin(a) / z).normalized();
            for (const auto &p : ends[side]) {
                m.pos.push_back({p.x(), p.y(), up});
                m.nor.push_back(QVector3D(out.x() * flat.x(), out.y() * flat.x(), flat.y()).normalized());
                m.uv.push_back({side % 2 == 0 ? 0.5f + p.x() / w : 0.5f + p.y() / w, 1 - float(i) / n});
            }
        }
        for (quint32 i = 0; i < quint32(n); ++i) {
            const quint32 k = base + i * 2;
            m.idx.insert(m.idx.end(), {k, k + 2, k + 1, k + 1, k + 2, k + 3});
        }
    }
    return m;
}

Mesh ridges(int count, float radius, float from, float height, float size)
{
    std::vector<PanelBox> b;
    for (int i = 0; i < count; ++i) {
        const float a = float(i) / count * 2 * float(M_PI);
        const QVector3D n(std::cos(a), 0, std::sin(a)), t(-std::sin(a), 0, std::cos(a));
        b.push_back({n * radius + QVector3D(0, from + height / 2, 0), n, {0, 1, 0}, t, {size, height / 2, size * 0.8f}});
    }
    return boxes(b);
}

static float scallopR(float a, float r, float depth, int count)
{
    const float f = a / (2 * float(M_PI)) * count;
    return r - depth * std::sin(float(M_PI) * (f - std::floor(f)));
}

Mesh scallop(float r, float depth, int count, float y0, float y1)
{
    Mesh m;
    const int per = 8;
    for (int c = 0; c < count; ++c) {
        const quint32 base = quint32(m.pos.size());
        for (int i = 0; i <= per; ++i) {
            const float f = float(i) / per, a = (c + f) / count * 2 * float(M_PI);
            const float rad = r - depth * std::sin(float(M_PI) * f);
            const float dr = -depth * float(M_PI) * std::cos(float(M_PI) * f) * count / (2 * float(M_PI));
            const QVector3D er(std::cos(a), 0, std::sin(a)), et(-std::sin(a), 0, std::cos(a));
            const QVector3D n = (er * rad - et * dr).normalized();
            for (float y : {y0, y1}) {
                m.pos.push_back(er * rad + QVector3D(0, y, 0));
                m.nor.push_back(n);
                m.uv.push_back({a / 6.2832f, y == y0 ? 0.f : 1.f});
            }
        }
        for (quint32 i = 0; i < quint32(per); ++i) {
            const quint32 k = base + i * 2;
            m.idx.insert(m.idx.end(), {k, k + 1, k + 2, k + 2, k + 1, k + 3});
        }
    }
    return m;
}

Mesh scallopLip(float r, float depth, int count, float inner, float y0, float y1)
{
    Mesh m;
    const int n = count * 8;
    for (int i = 0; i <= n; ++i) {
        const float a = float(i) / n * 2 * float(M_PI);
        const QVector3D er(std::cos(a), 0, std::sin(a));
        m.pos.push_back(er * scallopR(a, r, depth, count) + QVector3D(0, y0, 0));
        m.pos.push_back(er * inner + QVector3D(0, y1, 0));
        m.nor.push_back((er + QVector3D(0, 0.5f, 0)).normalized());
        m.nor.push_back((er * 0.35f + QVector3D(0, 1, 0)).normalized());
        m.uv.push_back({0, 0});
        m.uv.push_back({0, 1});
    }
    for (quint32 i = 0; i < quint32(n); ++i) {
        const quint32 k = i * 2;
        m.idx.insert(m.idx.end(), {k, k + 1, k + 2, k + 2, k + 1, k + 3});
    }
    return m;
}

Mesh bowl(float r)
{
    Mesh m;
    std::vector<std::pair<float, float>> rings = {{1.07f, 0}, {1.04f, 0.5f}, {1.0f, 0}};
    for (int i = 0; i <= 10; ++i) {
        const float k = 1 - float(i) / 10;
        rings.push_back({k, -0.85f * k});
    }
    const int sides = 48;
    for (auto [k, lean] : rings) {
        for (int s = 0; s <= sides; ++s) {
            const float a = float(s) / sides * 2 * float(M_PI), c = std::cos(a), q = std::sin(a);
            m.pos.push_back({k * r * c, 0, k * r * q});
            m.nor.push_back({lean * c, std::sqrt(1 - lean * lean), lean * q});
            m.uv.push_back({0.5f + k * c * 0.15f, 0.5f - k * q * 0.15f});
        }
    }
    const quint32 M = quint32(sides + 1);
    for (quint32 k = 0; k + 1 < quint32(rings.size()); ++k)
        for (quint32 s = 0; s < quint32(sides); ++s) {
            const quint32 a = k * M + s, b = a + M;
            m.idx.insert(m.idx.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    return m;
}

namespace {
std::vector<std::pair<QVector2D, QVector2D>> roundOutline(float w, float h, float rTop, float rBot, float inset = 0)
{
    std::vector<std::pair<QVector2D, QVector2D>> out;
    const struct { QVector2D c; float r, start; } corners[4] = {
        {{-w / 2 + rBot, -h / 2 + rBot}, rBot, 1.5f}, {{-w / 2 + rTop, h / 2 - rTop}, rTop, 1},
        {{w / 2 - rTop, h / 2 - rTop}, rTop, 0.5f}, {{w / 2 - rBot, -h / 2 + rBot}, rBot, 0}};
    for (const auto &c : corners)
        for (int i = 0; i <= 10; ++i) {
            const float a = (c.start - float(i) / 20) * float(M_PI);
            const QVector2D n(std::cos(a), std::sin(a));
            out.push_back({c.c + n * (c.r - inset), n});
        }
    return out;
}
} // namespace

void plates(float w, float h, float rTop, float rBot, float bevel, Mesh &face, Mesh &rim)
{
    const auto outer = roundOutline(w, h, rTop, rBot), inner = roundOutline(w, h, rTop, rBot, bevel);
    const int n = int(outer.size());
    auto uv = [&](QVector2D p) { return QVector2D(p.x() / w + 0.5f, 1 - (p.y() / h + 0.5f)); };
    face = Mesh();
    face.pos.push_back({0, 0, 0});
    face.nor.push_back({0, 0, 1});
    face.uv.push_back({0.5f, 0.5f});
    for (const auto &q : inner) {
        face.pos.push_back({q.first.x(), q.first.y(), 0});
        face.nor.push_back({0, 0, 1});
        face.uv.push_back(uv(q.first));
    }
    for (int i = 0; i < n; ++i) face.idx.insert(face.idx.end(), {0, quint32(1 + (i + 1) % n), quint32(1 + i)});
    rim = Mesh();
    for (int i = 0; i < n; ++i) {
        const QVector2D q = outer[i].second;
        const QVector3D s = QVector3D(q.x(), q.y(), 0.7f).normalized();
        rim.pos.push_back({inner[i].first.x(), inner[i].first.y(), 0});
        rim.pos.push_back({outer[i].first.x(), outer[i].first.y(), -0.00005f});
        rim.nor.push_back(s);
        rim.nor.push_back(s);
        rim.uv.push_back(uv(inner[i].first));
        rim.uv.push_back(uv(outer[i].first));
    }
    for (int i = 0; i < n; ++i) {
        const quint32 a = quint32(i * 2), b = quint32((i + 1) % n * 2);
        rim.idx.insert(rim.idx.end(), {a, b, b + 1, a, b + 1, a + 1});
    }
}

Mesh lid(float w, float h, float r, float rise)
{
    const auto all = roundOutline(w, h, r, r);
    std::vector<std::pair<QVector2D, QVector2D>> line(all.begin() + 11, all.begin() + 22);
    for (int i = 1; i < 24; ++i) {
        const float x = -w / 2 + r + (w - 2 * r) * float(i) / 24;
        line.push_back({{x, h / 2}, {0, 1}});
    }
    line.insert(line.end(), all.begin() + 22, all.begin() + 33);
    Mesh m;
    const float k = 0.91f;
    for (const auto &q : line) {
        const QVector3D n = QVector3D(q.second.x(), q.second.y(), 0.35f).normalized();
        const float u = q.first.x() / w + 0.5f;
        m.pos.push_back({q.first.x(), q.first.y(), -0.0001f});
        m.pos.push_back({q.first.x() * k, h / 2 + rise + (q.first.y() - h / 2) * k, -0.0002f});
        m.nor.push_back(n);
        m.nor.push_back(n);
        m.uv.push_back({u, 1});
        m.uv.push_back({u, 0});
    }
    for (quint32 i = 0; i + 1 < quint32(line.size()); ++i) {
        const quint32 a = i * 2;
        m.idx.insert(m.idx.end(), {a, a + 2, a + 3, a, a + 3, a + 1});
    }
    return m;
}

} // namespace mesh
} // namespace panel
