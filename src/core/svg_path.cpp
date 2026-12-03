#include "core/svg_path.h"

#include <cctype>
#include <cmath>
#include <cstdlib>

namespace annoter {

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Lexer {
    const char *p;

    void skip()
    {
        while (*p && (std::isspace((unsigned char)*p) || *p == ',')) ++p;
    }
    bool at_number()
    {
        skip();
        return *p == '-' || *p == '+' || *p == '.' || std::isdigit((unsigned char)*p);
    }
    // One number; "1.5.5" is 1.5 then .5, "2-3" is 2 then -3.
    bool number(double &out)
    {
        if (!at_number()) return false;
        const char *s = p;
        if (*p == '-' || *p == '+') ++p;
        bool dot = false, digits = false;
        while (std::isdigit((unsigned char)*p) || (*p == '.' && !dot)) {
            if (*p == '.') dot = true; else digits = true;
            ++p;
        }
        if (digits && (*p == 'e' || *p == 'E')) {
            const char *e = p + 1;
            if (*e == '-' || *e == '+') ++e;
            if (std::isdigit((unsigned char)*e)) {
                p = e;
                while (std::isdigit((unsigned char)*p)) ++p;
            }
        }
        if (!digits) return false;
        char buf[64];
        size_t n = (size_t)(p - s);
        if (n > sizeof buf - 1) n = sizeof buf - 1;
        for (size_t i = 0; i < n; ++i) buf[i] = s[i];
        buf[n] = 0;
        out = std::strtod(buf, nullptr);
        return true;
    }
    // Arc flags may be written without separators: "a1 1 0 01 2 2".
    bool flag(int &out)
    {
        skip();
        if (*p == '0' || *p == '1') {
            out = *p - '0';
            ++p;
            return true;
        }
        return false;
    }

};

struct Builder {
    std::vector<SubPath> out;
    double cx = 0, cy = 0;     // current point
    double sx = 0, sy = 0;     // start of the subpath
    double lcx = 0, lcy = 0;   // last control point (S / T)
    char last = 0;

    void move(double x, double y)
    {
        out.push_back({});
        out.back().points.push_back({(float)x, (float)y});
        cx = sx = x;
        cy = sy = y;
    }
    void line(double x, double y)
    {
        if (out.empty()) move(cx, cy);
        out.back().points.push_back({(float)x, (float)y});
        cx = x;
        cy = y;
    }
    void close()
    {
        if (out.empty()) return;
        out.back().closed = true;
        cx = sx;
        cy = sy;
        // a command after Z starts a new subpath at the same point
        out.push_back({});
        out.back().points.push_back({(float)cx, (float)cy});
    }
    void cubic(double x1, double y1, double x2, double y2, double x, double y)
    {
        const double x0 = cx, y0 = cy;
        const int n = 12;
        for (int i = 1; i <= n; ++i) {
            const double t = (double)i / n, u = 1 - t;
            line(u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x,
                 u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y);
        }
        lcx = x2;
        lcy = y2;
    }
    void quad(double x1, double y1, double x, double y)
    {
        const double x0 = cx, y0 = cy;
        const int n = 10;
        for (int i = 1; i <= n; ++i) {
            const double t = (double)i / n, u = 1 - t;
            line(u * u * x0 + 2 * u * t * x1 + t * t * x, u * u * y0 + 2 * u * t * y1 + t * t * y);
        }
        lcx = x1;
        lcy = y1;
    }
    // SVG 1.1 implementation notes, F.6.5: endpoint to centre parameterisation.
    void arc(double rx, double ry, double phi_deg, int large, int sweep, double x, double y)
    {
        const double x1 = cx, y1 = cy;
        if (x1 == x && y1 == y) return;
        rx = std::fabs(rx);
        ry = std::fabs(ry);
        if (rx == 0 || ry == 0) {
            line(x, y);
            return;
        }
        const double phi = phi_deg * kPi / 180, cp = std::cos(phi), sp = std::sin(phi);
        const double dx = (x1 - x) / 2, dy = (y1 - y) / 2;
        const double x1p = cp * dx + sp * dy, y1p = -sp * dx + cp * dy;
        const double lambda = x1p * x1p / (rx * rx) + y1p * y1p / (ry * ry);
        if (lambda > 1) {
            const double s = std::sqrt(lambda);
            rx *= s;
            ry *= s;
        }
        double num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
        const double den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
        double coef = den > 0 && num > 0 ? std::sqrt(num / den) : 0;
        if (large == sweep) coef = -coef;
        const double cxp = coef * rx * y1p / ry, cyp = -coef * ry * x1p / rx;
        const double ccx = cp * cxp - sp * cyp + (x1 + x) / 2;
        const double ccy = sp * cxp + cp * cyp + (y1 + y) / 2;
        auto angle = [](double ux, double uy, double vx, double vy) {
            return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
        };
        const double t1 = angle(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry);
        double dt = angle((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry);
        if (!sweep && dt > 0) dt -= 2 * kPi;
        if (sweep && dt < 0) dt += 2 * kPi;
        int n = (int)std::ceil(std::fabs(dt) / (kPi / 18));
        if (n < 2) n = 2;
        for (int i = 1; i <= n; ++i) {
            const double t = t1 + dt * i / n;
            if (i == n) {
                line(x, y);
            } else {
                const double ex = rx * std::cos(t), ey = ry * std::sin(t);
                line(cp * ex - sp * ey + ccx, sp * ex + cp * ey + ccy);
            }
        }
    }
};

}  // namespace

std::vector<SubPath> parse_svg_path(const char *d)
{
    Builder b;
    Lexer lx{d ? d : ""};
    char cmd = 0;
    for (;;) {
        lx.skip();
        if (!*lx.p) break;
        if (std::isalpha((unsigned char)*lx.p)) {
            cmd = *lx.p++;
        } else if (!cmd) {
            break;
        }
        const bool rel = std::islower((unsigned char)cmd) != 0;
        const double ox = rel ? b.cx : 0, oy = rel ? b.cy : 0;
        double a[7];
        int f1 = 0, f2 = 0;
        bool ok = true;
        switch (std::toupper((unsigned char)cmd)) {
        case 'M':
            ok = lx.number(a[0]) && lx.number(a[1]);
            if (ok) {
                b.move(ox + a[0], oy + a[1]);
                cmd = rel ? 'l' : 'L';   // further pairs are line-tos
            }
            break;
        case 'L':
            ok = lx.number(a[0]) && lx.number(a[1]);
            if (ok) b.line(ox + a[0], oy + a[1]);
            break;
        case 'H':
            ok = lx.number(a[0]);
            if (ok) b.line(ox + a[0], b.cy);
            break;
        case 'V':
            ok = lx.number(a[0]);
            if (ok) b.line(b.cx, oy + a[0]);
            break;
        case 'C':
            ok = lx.number(a[0]) && lx.number(a[1]) && lx.number(a[2]) && lx.number(a[3]) &&
                 lx.number(a[4]) && lx.number(a[5]);
            if (ok) b.cubic(ox + a[0], oy + a[1], ox + a[2], oy + a[3], ox + a[4], oy + a[5]);
            break;
        case 'S': {
            ok = lx.number(a[0]) && lx.number(a[1]) && lx.number(a[2]) && lx.number(a[3]);
            if (ok) {
                const char L = (char)std::toupper((unsigned char)b.last);
                const bool refl = L == 'C' || L == 'S';
                const double x1 = refl ? 2 * b.cx - b.lcx : b.cx, y1 = refl ? 2 * b.cy - b.lcy : b.cy;
                b.cubic(x1, y1, ox + a[0], oy + a[1], ox + a[2], oy + a[3]);
            }
            break;
        }
        case 'Q':
            ok = lx.number(a[0]) && lx.number(a[1]) && lx.number(a[2]) && lx.number(a[3]);
            if (ok) b.quad(ox + a[0], oy + a[1], ox + a[2], oy + a[3]);
            break;
        case 'A':
            ok = lx.number(a[0]) && lx.number(a[1]) && lx.number(a[2]) && lx.flag(f1) && lx.flag(f2) &&
                 lx.number(a[3]) && lx.number(a[4]);
            if (ok) b.arc(a[0], a[1], a[2], f1, f2, ox + a[3], oy + a[4]);
            break;
        case 'Z':
            b.close();
            b.last = cmd;
            cmd = 0;
            continue;
        default:
            ok = false;
        }
        if (!ok) break;
        b.last = cmd;
    }
    // drop the empty subpaths left by Z and lone move-tos
    std::vector<SubPath> out;
    for (auto &s : b.out)
        if (s.points.size() >= 2) out.push_back(std::move(s));
    return out;
}

}  // namespace annoter
