//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Draws the devices of no brand that the gallery shows, by marching rays through their shapes.
//
//     c++ -std=c++20 -O3 -pthread script/resources/device_pictures.cpp -o device_pictures
//     device_pictures <earbuds|case|headphones> <width> <height> | magick -size <w>x<h> -depth 8 rgba:- x.png

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

namespace {
struct Vec {
    double x = 0, y = 0, z = 0;
};

Vec operator+(Vec a, Vec b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec operator-(Vec a, Vec b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec operator*(Vec a, double s) {
    return {a.x * s, a.y * s, a.z * s};
}

double dot(Vec a, Vec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

double length(Vec a) {
    return std::sqrt(dot(a, a));
}

Vec normalize(Vec a) {
    return a * (1 / length(a));
}

double smoothstep(double from, double to, double value) {
    const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

Vec turnX(Vec p, double angle) {
    const double c = std::cos(angle), s = std::sin(angle);
    return {p.x, c * p.y - s * p.z, s * p.y + c * p.z};
}

Vec turnY(Vec p, double angle) {
    const double c = std::cos(angle), s = std::sin(angle);
    return {c * p.x + s * p.z, p.y, -s * p.x + c * p.z};
}

Vec turnZ(Vec p, double angle) {
    const double c = std::cos(angle), s = std::sin(angle);
    return {c * p.x - s * p.y, s * p.x + c * p.y, p.z};
}

// Shapes, as the distance to them.
double ellipsoid(Vec p, Vec radii) {
    const Vec a{p.x / radii.x, p.y / radii.y, p.z / radii.z};
    const Vec b{a.x / radii.x, a.y / radii.y, a.z / radii.z};
    const double k = length(a);
    return k < 1e-6 ? -std::min({radii.x, radii.y, radii.z}) : k * (k - 1) / length(b);
}

double capsule(Vec p, Vec a, Vec b, double radius) {
    const Vec pa = p - a, ba = b - a;
    return length(pa - ba * std::clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0)) - radius;
}

double box(Vec p, Vec half, double radius) {
    const Vec q{
        std::abs(p.x) - half.x + radius, std::abs(p.y) - half.y + radius, std::abs(p.z) - half.z + radius
    };
    return length({std::max(q.x, 0.0), std::max(q.y, 0.0), std::max(q.z, 0.0)}) +
           std::min(std::max({q.x, q.y, q.z}), 0.0) - radius;
}

// Along x.
double cylinder(Vec p, double radius, double half, double rounding) {
    const double dx = std::abs(p.x) - half + rounding, dr = std::hypot(p.y, p.z) - radius + rounding;
    return std::hypot(std::max(dx, 0.0), std::max(dr, 0.0)) + std::min(std::max(dx, dr), 0.0) - rounding;
}

double joined(double a, double b, double k) {
    const double h = std::max(k - std::abs(a - b), 0.0) / k;
    return std::min(a, b) - h * h * k / 4;
}

struct Material {
    Vec color;
    // How much of what is around it reflects.
    double gloss = 0.5;
};

struct Hit {
    double distance;
    Material material;
};

Hit nearer(Hit a, Hit b) {
    return a.distance < b.distance ? a : b;
}

const Material shell{{0.075, 0.13, 0.24}, 0.7};
const Material rubber{{0.05, 0.07, 0.11}, 0.15};
const Material grille{{0.03, 0.03, 0.04}, 0.2};
const Material metal{{0.42, 0.44, 0.48}, 0.9};
const Material cream{{0.52, 0.47, 0.40}, 0.5};
const Material cushion{{0.20, 0.17, 0.14}, 0.1};
const Material light{{0.5, 1.6, 0.8}, 0};

Hit earbud(Vec p) {
    const Vec head = turnZ(p - Vec{0, 0.42, 0}, 0.35);
    double body = ellipsoid(head, {0.50, 0.40, 0.40});
    body = joined(body, capsule(p, {-0.20, 0.30, 0.02}, {-0.24, -0.72, 0.02}, 0.135), 0.30);
    Hit hit{body, shell};
    const Vec tip = turnZ(p - Vec{0.44, 0.22, 0.06}, 0.45);
    hit = nearer(
        hit,
        {joined(
             ellipsoid(tip - Vec{0.10, 0, 0}, {0.20, 0.27, 0.27}),
             capsule(tip, {-0.1, 0, 0}, {0.1, 0, 0}, 0.2),
             0.1
         ),
         rubber}
    );
    const Vec slot = turnZ(p - Vec{-0.16, 0.56, 0.34}, 0.5);
    hit = nearer(hit, {ellipsoid(slot, {0.17, 0.055, 0.06}), grille});
    hit = nearer(hit, {capsule(p, {-0.24, -0.83, 0.02}, {-0.24, -0.84, 0.02}, 0.09), metal});
    return hit;
}

Hit scene(const std::string &name, Vec p) {
    if (name == "earbuds") {
        const Vec left = turnY(p - Vec{-0.80, 0, 0}, -0.45),
                  right = turnY(Vec{-p.x, p.y, p.z} - Vec{-0.80, 0, 0}, -0.45);
        return nearer(earbud(left), earbud(right));
    }
    if (name == "case") {
        const Vec q = turnY(turnX(p, 0.10), 0.0);
        double body = box(q, {1.28, 0.92, 0.46}, 0.44);
        // The seam of its lid.
        body = std::max(body, 0.012 - std::hypot(q.y - 0.34, std::max(0.0, -body)));
        Hit hit{body, shell};
        return nearer(hit, {ellipsoid(q - Vec{0, 0.02, 0.455}, {0.028, 0.028, 0.016}), light});
    }
    // Headphones.
    const Vec q = turnY(turnX(p, 0.12), 0.62);
    const double angle = std::atan2(q.y - 0.05, q.x);
    const Vec arc{std::hypot(q.x / 0.93, q.y - 0.05) - 0.98, 0, q.z};
    const double thick = 0.055 + 0.035 * smoothstep(0.2, 1.3, std::sin(angle) + 0.2);
    double band =
        std::hypot(std::max(std::abs(arc.x) - thick, 0.0), std::max(std::abs(arc.z) - 0.13, 0.0)) - 0.03;
    band = std::max(band, -(q.y - 0.05));
    Hit hit{band, cream};
    for (const double side : {-1.0, 1.0}) {
        const Vec cup = turnZ(Vec{q.x * side, q.y, q.z} - Vec{0.92, -0.42, 0}, 0.10);
        hit = nearer(
            hit, {capsule(Vec{q.x * side, q.y, q.z}, {0.91, 0.10, 0}, {0.96, -0.30, 0}, 0.055), metal}
        );
        const Vec tall{cup.x, cup.y / 1.18, cup.z};
        hit = nearer(hit, {cylinder(tall - Vec{0.09, 0, 0}, 0.47, 0.15, 0.13), cream});
        hit = nearer(hit, {cylinder(tall - Vec{-0.15, 0, 0}, 0.46, 0.12, 0.10), cushion});
    }
    return hit;
}

// What a photographer has around: a large light above, a strip at each side and a floor.
Vec surroundings(Vec d) {
    double value = 0.35 + 0.35 * smoothstep(-0.6, 1.0, d.y);
    value += 1.5 * smoothstep(0.55, 0.85, d.y) * smoothstep(-0.7, 0.1, d.z);
    value += 1.3 * smoothstep(0.06, 0.0, std::abs(d.x + 0.72) - 0.10) * smoothstep(-0.75, -0.35, d.y) *
             smoothstep(-0.2, 0.3, d.z);
    value += 0.7 * smoothstep(0.06, 0.0, std::abs(d.x - 0.80) - 0.07) * smoothstep(-0.75, -0.35, d.y) *
             smoothstep(-0.2, 0.3, d.z);
    return {value, value, value * 1.02};
}

Vec shade(const std::string &name, Vec p, Vec eye) {
    const auto distance = [&](Vec at) { return scene(name, at).distance; };
    const double e = 0.0015;
    const Vec n = normalize(
        {distance({p.x + e, p.y, p.z}) - distance({p.x - e, p.y, p.z}),
         distance({p.x, p.y + e, p.z}) - distance({p.x, p.y - e, p.z}),
         distance({p.x, p.y, p.z + e}) - distance({p.x, p.y, p.z - e})}
    );
    const auto material = scene(name, p).material;
    double open = 0;
    for (int step = 1; step <= 6; ++step) {
        const double reach = 0.05 * step;
        open += (reach - distance(p + n * reach)) / (1 << step);
    }
    open = std::clamp(1 - 2.6 * open, 0.0, 1.0);
    const Vec key = normalize({-0.45, 0.75, 0.75});
    double lit = 1;
    for (double t = 0.03; t < 2.5;) {
        const double free = distance(p + key * t);
        lit = std::min(lit, 5 * free / t);
        if (free < 0.001) {
            break;
        }
        t += std::clamp(free, 0.02, 0.2);
    }
    lit = std::clamp(lit, 0.0, 1.0);
    const double sky = 0.55 + 0.45 * n.y;
    const Vec diffuse =
        material.color * ((0.30 + 0.55 * sky) * open + 0.95 * std::max(0.0, dot(n, key)) * lit);
    const double facing = std::max(0.0, -dot(n, eye));
    const double mirror = material.gloss * (0.05 + 0.95 * std::pow(1 - facing, 4)) * (0.35 + 0.65 * open);
    const Vec reflected = eye - n * (2 * dot(n, eye));
    return diffuse + surroundings(reflected) * std::min(mirror, 0.85);
}

double encode(double value) {
    // A soft shoulder, and the curve of sRGB.
    value = value / (1 + 0.18 * value);
    value = std::clamp(value, 0.0, 1.0);
    return value <= 0.0031308 ? value * 12.92 : 1.055 * std::pow(value, 1 / 2.4) - 0.055;
}
} // namespace

int main(int count, char **values) {
    if (count != 4) {
        std::fprintf(stderr, "device_pictures <earbuds|case|headphones> <width> <height>\n");
        return 2;
    }
    const std::string name = values[1];
    const int width = std::atoi(values[2]), height = std::atoi(values[3]);
    if (width < 1 || height < 1) {
        return 2;
    }
    constexpr int samples = 4;
    // How much of the scene is as wide as the picture.
    const double across = name == "case" ? 2.74 : name == "earbuds" ? 2.9 : 2.9;
    const double middle = name == "earbuds" ? -0.03 : name == "headphones" ? 0.02 : 0;
    std::vector<unsigned char> pixels(size_t(width) * height * 4);
    const auto row = [&](int y) {
        for (int x = 0; x < width; ++x) {
            Vec sum;
            int hits = 0;
            for (int sample = 0; sample < samples * samples; ++sample) {
                const double sx = x + (sample % samples + 0.5) / samples,
                             sy = y + (sample / samples + 0.5) / samples;
                const Vec target{
                    (sx / width - 0.5) * across, middle - (sy / height - 0.5) * across * height / width, 0
                };
                const Vec camera{0, 0, 11};
                const Vec ray = normalize(target - camera);
                double t = 8.5;
                while (t < 14) {
                    const double free = scene(name, camera + ray * t).distance;
                    if (free < 0.0006) {
                        sum = sum + shade(name, camera + ray * t, ray);
                        ++hits;
                        break;
                    }
                    t += free * 0.8;
                }
            }
            auto *pixel = &pixels[(size_t(y) * width + x) * 4];
            if (hits) {
                const Vec color = sum * (1.0 / hits);
                pixel[0] = std::lround(encode(color.x) * 255);
                pixel[1] = std::lround(encode(color.y) * 255);
                pixel[2] = std::lround(encode(color.z) * 255);
            }
            pixel[3] = std::lround(255.0 * hits / (samples * samples));
        }
    };
    const int threads = std::max(1u, std::thread::hardware_concurrency() / 2);
    std::vector<std::thread> workers;
    for (int index = 0; index < threads; ++index) {
        workers.emplace_back([&, index] {
            for (int y = index; y < height; y += threads) {
                row(y);
            }
        });
    }
    for (auto &worker : workers) {
        worker.join();
    }
    return std::fwrite(pixels.data(), 1, pixels.size(), stdout) == pixels.size() ? 0 : 1;
}
