//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/GlassLayers/GlassLayers.h"
#include "Scene/BackdropLayer.h"
#include "Scene/PortalLayer.h"
#include "Scene/SDFElementLayer.h"
#include "Scene/SDFLayer.h"
#include "Morphglass/Views/View/MultiLayer.h"
#include "Morphglass/Application/Window.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

namespace morphglass::detail::glass {
namespace {
// Room for the outer refraction, bleed and shadow around the contour.
constexpr double materialMargin = 48;

// A contour field: an SDF layer whose element layers are the shapes, one element per shape.
struct Contour {
    std::shared_ptr<lightmorph::SDFLayer> field;
    std::shared_ptr<lightmorph::Layer> container = std::make_shared<lightmorph::Layer>();
    std::vector<std::shared_ptr<lightmorph::SDFElementLayer>> elements;

    void update(
        const std::vector<GlassShape> &shapes,
        lightmorph::Rect extent,
        double smoothness,
        double gaussianRadius,
        double gradientOvalization
    ) {
        field->setFrame(extent);
        container->setFrame({0, 0, extent.size.width, extent.size.height});
        field->setGaussianRadius(gaussianRadius);
        field->setSmoothness(smoothness);
        while (elements.size() > shapes.size()) {
            elements.back()->removeFromSuperlayer();
            elements.pop_back();
        }
        while (elements.size() < shapes.size()) {
            auto element = std::make_shared<lightmorph::SDFElementLayer>();
            // Treat tracked elements as filled for SDF hit testing.
            element->setHitTestsAsFill(true);
            container->addSublayer(element);
            elements.push_back(element);
        }
        for (size_t index = 0; index < shapes.size(); ++index) {
            const auto &shape = shapes[index];
            const double width = std::max(0.0, shape.rect.size.width);
            const double height = std::max(0.0, shape.rect.size.height);
            // The radius is at most half the shorter side.
            const auto clamp = [&](double radius) {
                return std::min(std::max(0.0, radius), std::min(width, height) / 2);
            };
            auto &element = *elements[index];
            element.setBounds({0, 0, width, height});
            element.setPosition(
                {shape.rect.origin.x - extent.origin.x + width / 2,
                 shape.rect.origin.y - extent.origin.y + height / 2}
            );
            element.setTransform(shape.transform);
            if (shape.cornerRadii) {
                const auto &radii = *shape.cornerRadii;
                element.setCornerRadii(
                    {clamp(radii.topLeft),
                     clamp(radii.bottomLeft),
                     clamp(radii.bottomRight),
                     clamp(radii.topRight)}
                );
            } else {
                element.setCornerRadius(clamp(shape.cornerRadius));
            }
            element.setCornerCurve(shape.cornerCurve);
            element.setGradientOvalization(gradientOvalization);
        }
    }
};

std::optional<GlassShape> trackedElementShape(const View &group, const std::shared_ptr<View> &view) {
    // The radii and curve are the view's layer's; its outermost layer carries the geometry when an
    // effect wraps the view (MultiLayer), as Flex does during contact.
    const auto layer = view->layer();
    const auto bounds = view->bounds();
    if (!(bounds.size.width > 0) || !(bounds.size.height > 0)) {
        return std::nullopt;
    }
    const auto self = std::const_pointer_cast<View>(group.shared_from_this());
    const lightmorph::Point corners[] = {
        bounds.origin,
        {bounds.origin.x + bounds.size.width, bounds.origin.y},
        {bounds.origin.x + bounds.size.width, bounds.origin.y + bounds.size.height},
        {bounds.origin.x, bounds.origin.y + bounds.size.height},
    };
    lightmorph::Point mapped[4];
    // The element matches the drawn geometry of the view's outermost layer (its property matches),
    // so the corners map through the drawn transforms, Flex included.
    for (size_t index = 0; index < 4; ++index) {
        const auto point = view->convertDrawnPointToView(corners[index], self);
        if (!point) {
            return std::nullopt;
        }
        mapped[index] = *point;
    }
    double minX = mapped[0].x;
    double minY = mapped[0].y;
    double maxX = minX;
    double maxY = minY;
    for (const auto &point : mapped) {
        minX = std::min(minX, point.x);
        minY = std::min(minY, point.y);
        maxX = std::max(maxX, point.x);
        maxY = std::max(maxY, point.y);
    }
    // The corner matrix's 2 x 2 part: the images of the bounds' unit axes.
    const double a = (mapped[1].x - mapped[0].x) / bounds.size.width;
    const double b = (mapped[1].y - mapped[0].y) / bounds.size.width;
    const double c = (mapped[3].x - mapped[0].x) / bounds.size.height;
    const double d = (mapped[3].y - mapped[0].y) / bounds.size.height;
    const double length = std::max(std::hypot(b, d), std::hypot(a, c));
    const double scale = length > 0 ? std::abs(a * d - b * c) / length : 0;
    GlassShape shape{{minX, minY, maxX - minX, maxY - minY}, 0, layer->cornerCurve()};
    // Along the axes the rectangle around it is the element itself.
    constexpr double turned = 1e-6;
    if (scale > 0 && std::max(std::abs(a), std::abs(d)) > turned * length &&
        std::max(std::abs(b), std::abs(c)) > turned * length) {
        const lightmorph::Size size{bounds.size.width * scale, bounds.size.height * scale};
        shape.rect = {
            (minX + maxX - size.width) / 2, (minY + maxY - size.height) / 2, size.width, size.height
        };
        shape.transform.m11 = a / scale;
        shape.transform.m12 = b / scale;
        shape.transform.m21 = c / scale;
        shape.transform.m22 = d / scale;
    }
    if (layer->hasExplicitCornerRadii()) {
        const auto &radii = layer->cornerRadii();
        shape.cornerRadii = lightmorph::CornerRadii{
            radii.topLeft * scale, radii.bottomLeft * scale, radii.bottomRight * scale, radii.topRight * scale
        };
    } else {
        shape.cornerRadius = layer->cornerRadius() * scale;
    }
    return shape;
}

// The rectangle around both, with the larger radii.
void unite(GlassShape &shape, const GlassShape &other) {
    const auto a = shape.extent();
    const auto b = other.extent();
    shape.transform = {};
    const double minX = std::min(a.origin.x, b.origin.x);
    const double minY = std::min(a.origin.y, b.origin.y);
    const double maxX = std::max(a.origin.x + a.size.width, b.origin.x + b.size.width);
    const double maxY = std::max(a.origin.y + a.size.height, b.origin.y + b.size.height);
    shape.rect = {minX, minY, maxX - minX, maxY - minY};
    if (shape.cornerRadii || other.cornerRadii) {
        const auto radiiOf = [](const GlassShape &of) {
            return of.cornerRadii.value_or(
                lightmorph::CornerRadii{of.cornerRadius, of.cornerRadius, of.cornerRadius, of.cornerRadius}
            );
        };
        const auto first = radiiOf(shape);
        const auto second = radiiOf(other);
        shape.cornerRadii = lightmorph::CornerRadii{
            std::max(first.topLeft, second.topLeft),
            std::max(first.bottomLeft, second.bottomLeft),
            std::max(first.bottomRight, second.bottomRight),
            std::max(first.topRight, second.topRight)
        };
    } else {
        shape.cornerRadius = std::max(shape.cornerRadius, other.cornerRadius);
    }
}
} // namespace

lightmorph::Rect GlassShape::extent() const {
    const double width =
        std::abs(transform.m11) * rect.size.width + std::abs(transform.m21) * rect.size.height;
    const double height =
        std::abs(transform.m12) * rect.size.width + std::abs(transform.m22) * rect.size.height;
    return {
        rect.origin.x + (rect.size.width - width) / 2,
        rect.origin.y + (rect.size.height - height) / 2,
        width,
        height
    };
}

struct GlassGroupView::Storage {
    struct Tracker {
        std::weak_ptr<View> view;
        // Matches the view's geometry synchronously so every geometry change propagates to the group.
        std::shared_ptr<lightmorph::Layer> layer;
        // Moves the geometry match to the view's new outermost layer.
        std::shared_ptr<MultiLayerObserver> observer;
    };

    struct TrackedElement {
        std::weak_ptr<View> view;
        // Of the view, and of those that carry it within what the group is in: a button carries its glass.
        std::vector<Tracker> trackers;
        std::optional<std::string> unionIdentifier;
    };

    class OutermostLayerObserver final : public MultiLayerObserver {
        public:
        explicit OutermostLayerObserver(std::shared_ptr<lightmorph::Layer> tracker)
            : tracker_(std::move(tracker)) {}

        void outermostLayerDidChange(const std::shared_ptr<View> &view) override {
            matchGeometry(*tracker_, *view);
        }

        static void matchGeometry(lightmorph::Layer &tracker, const View &view) {
            tracker.setPropertyMatch(
                view.outermostLayer(),
                lightmorph::LayerProperty::Bounds | lightmorph::LayerProperty::Position |
                    lightmorph::LayerProperty::AnchorPoint | lightmorph::LayerProperty::Transform |
                    lightmorph::LayerProperty::CompositesInParent
            );
            tracker.setPropertyMatch(
                view.layer(), lightmorph::LayerProperty::CornerRadii | lightmorph::LayerProperty::CornerCurve
            );
        }

        private:
        std::shared_ptr<lightmorph::Layer> tracker_;
    };

    // In place of the views that it followed.
    static void
    follow(GlassGroupView &group, TrackedElement &element, const std::vector<std::shared_ptr<View>> &views) {
        for (const auto &tracker : element.trackers) {
            if (const auto view = tracker.view.lock()) {
                view->removeMultiLayerObserver(tracker.observer);
            }
            tracker.layer->removeChangeObserver(&group);
        }
        element.trackers.clear();
        for (const auto &view : views) {
            auto layer = std::make_shared<lightmorph::Layer>();
            layer->setName("GlassGroupTrackedElement");
            OutermostLayerObserver::matchGeometry(*layer, *view);
            layer->addChangeObserver(&group, [&group](lightmorph::LayerChange) {
                group.updateTrackedElements();
            });
            auto observer = std::make_shared<OutermostLayerObserver>(layer);
            view->addMultiLayerObserver(observer);
            element.trackers.push_back({view, layer, observer});
        }
    }

    std::vector<TrackedElement> trackedElements_;
    Contour contour_;
    std::shared_ptr<lightmorph::SDFLayer> highlightContour_;
    std::shared_ptr<lightmorph::PortalLayer> highlightPortal_;
    std::unique_ptr<GlassLayers> layers_;
    double smoothness_ = 0;
    double gaussianRadius_ = 0;
};

GlassGroupView::GlassGroupView(const std::optional<std::string> &backdropGroupName)
    : backdropGroupName_(backdropGroupName), storage_(std::make_unique<Storage>()) {
    setUserInteractionEnabled(false);
    layer()->setName("GlassGroup");
    auto &s = *storage_;
    const auto makeField = [] {
        auto field = std::make_shared<lightmorph::SDFLayer>();
        field->setCompositesInParent(false);
        return field;
    };
    s.contour_.field = makeField();
    s.contour_.field->setName("GlassGroupContour");
    layer()->addSublayer(s.contour_.field);
    s.contour_.field->addSublayer(s.contour_.container);
    // The highlight contour is the coverage of the ordinary highlight layer (GlassLayers): it composites
    // in that layer, whose vibrant matrix keeps it from being drawn itself.
    s.highlightContour_ = std::make_shared<lightmorph::SDFLayer>();
    s.highlightPortal_ = std::make_shared<lightmorph::PortalLayer>();
    s.highlightPortal_->setSourceLayer(s.contour_.container);
    s.highlightContour_->addSublayer(s.highlightPortal_);
    s.layers_ = std::make_unique<GlassLayers>(s.contour_.field, s.highlightContour_);
    updateBackdropGroup();
    for (const auto &stage : s.layers_->stages()) {
        layer()->addSublayer(stage);
    }
    s.layers_->apply(GlassMaterialProvider::resolve({}));
    s.layers_->setDisplayScale(traitCollection().displayScale);
}

void GlassGroupView::didMoveToWindow() {
    View::didMoveToWindow();
    updateBackdropGroup();
}

void GlassGroupView::updateBackdropGroup() {
    const auto window = this->window();
    const auto group = window ? window->backdropGroupName() : std::nullopt;
    const bool isOfWindow = !backdropGroupName_ || (prefersWindowBackdropGroup_ && group);
    static_cast<lightmorph::BackdropLayer &>(*storage_->layers_->backdropStage())
        .setGroupName(isOfWindow ? group : backdropGroupName_);
}

void GlassGroupView::setPrefersWindowBackdropGroup(bool prefers) {
    prefersWindowBackdropGroup_ = prefers;
    updateBackdropGroup();
}

GlassGroupView::~GlassGroupView() {
    for (auto &element : storage_->trackedElements_) {
        storage_->follow(*this, element, {});
    }
}

void GlassGroupView::setShapes(std::vector<GlassShape> shapes) {
    std::erase_if(shapes, [](const GlassShape &shape) {
        return !(shape.rect.size.width > 0) || !(shape.rect.size.height > 0);
    });
    if (shapes == shapes_) {
        return;
    }
    shapes_ = std::move(shapes);
    updateTrackedElements();
}

void GlassGroupView::addTrackedElement(const std::shared_ptr<View> &view) {
    std::vector<std::shared_ptr<View>> carriers{view};
    for (auto parent = view->superview(); parent && !isDescendantOfView(parent);
         parent = parent->superview()) {
        carriers.push_back(parent);
    }
    auto &elements = storage_->trackedElements_;
    auto element =
        std::ranges::find_if(elements, [&](const auto &entry) { return entry.view.lock() == view; });
    if (element == elements.end()) {
        element = elements.insert(element, {view, {}, std::nullopt});
    } else if (std::ranges::equal(element->trackers, carriers, {}, [](const auto &tracker) {
                   return tracker.view.lock();
               })) {
        return;
    }
    storage_->follow(*this, *element, carriers);
    updateTrackedElements();
}

void GlassGroupView::removeTrackedElement(const std::shared_ptr<View> &view) {
    if (!view) {
        return;
    }
    auto &elements = storage_->trackedElements_;
    bool removed = false;
    for (auto it = elements.begin(); it != elements.end();) {
        const auto tracked = it->view.lock();
        if (!tracked || tracked == view) {
            storage_->follow(*this, *it, {});
            it = elements.erase(it);
            removed = true;
        } else {
            ++it;
        }
    }
    if (removed) {
        updateTrackedElements();
    }
}

void GlassGroupView::setTrackedElementUnion(
    const std::shared_ptr<View> &view, std::optional<std::string> identifier
) {
    for (auto &element : storage_->trackedElements_) {
        if (element.view.lock() == view && element.unionIdentifier != identifier) {
            element.unionIdentifier = std::move(identifier);
            updateTrackedElements();
            return;
        }
    }
}

void GlassGroupView::layoutSubviews() {
    View::layoutSubviews();
    // The group's own placement relative to the tracked views.
    updateTrackedElements();
}

void GlassGroupView::updateTrackedElements() {
    std::vector<GlassShape> shapes = shapes_;
    std::map<std::string, size_t> unions;
    for (const auto &element : storage_->trackedElements_) {
        // The group draws it, so what carries it cannot hide it by itself.
        const bool isHidden = std::ranges::any_of(element.trackers, [](const auto &tracker) {
            const auto view = tracker.view.lock();
            return view && view->isHidden();
        });
        if (const auto view = element.view.lock(); view && !isHidden) {
            if (const auto shape = trackedElementShape(*this, view)) {
                if (!(shape->rect.size.width > 0) || !(shape->rect.size.height > 0)) {
                    continue;
                }
                if (element.unionIdentifier) {
                    const auto [found, isFirst] = unions.try_emplace(*element.unionIdentifier, shapes.size());
                    if (!isFirst) {
                        unite(shapes[found->second], *shape);
                        continue;
                    }
                }
                shapes.push_back(*shape);
            }
        }
    }
    if (shapes == contourShapes_) {
        return;
    }
    contourShapes_ = std::move(shapes);
    updateGeometry();
}

void GlassGroupView::setSmoothness(double smoothness) {
    if (storage_->smoothness_ != smoothness) {
        storage_->smoothness_ = smoothness;
        updateGeometry();
    }
}

void GlassGroupView::setGaussianRadius(double radius) {
    radius = std::max(0.0, radius);
    if (storage_->gaussianRadius_ != radius) {
        storage_->gaussianRadius_ = radius;
        updateGeometry();
    }
}

double GlassGroupView::gaussianRadius() const {
    return storage_->gaussianRadius_;
}

void GlassGroupView::setResolvedGlass(const ResolvedGlass &glass) {
    const double margin = sdfBackdropMargin(storage_->layers_->resolvedGlass());
    storage_->layers_->apply(glass);
    if (sdfBackdropMargin(glass) != margin) {
        updateGeometry();
    }
}

void GlassGroupView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    storage_->layers_->setDisplayScale(traitCollection().displayScale);
}

const ResolvedGlass &GlassGroupView::resolvedGlass() const {
    return storage_->layers_->resolvedGlass();
}

void GlassGroupView::updateGeometry() {
    auto &s = *storage_;
    const bool visible = !contourShapes_.empty();
    for (const auto &stage : s.layers_->stages()) {
        stage->setCompositesInParent(visible);
    }
    if (!visible) {
        return;
    }
    double minX = contourShapes_.front().extent().origin.x;
    double minY = contourShapes_.front().extent().origin.y;
    double maxX = minX;
    double maxY = minY;
    for (const auto &shape : contourShapes_) {
        const auto rect = shape.extent();
        minX = std::min(minX, rect.origin.x);
        minY = std::min(minY, rect.origin.y);
        maxX = std::max(maxX, rect.origin.x + rect.size.width);
        maxY = std::max(maxY, rect.origin.y + rect.size.height);
    }
    // Stages extend beyond the contour so refraction, bleed and shadow have room.
    const lightmorph::Rect extent{
        minX - materialMargin,
        minY - materialMargin,
        maxX - minX + 2 * materialMargin,
        maxY - minY + 2 * materialMargin
    };
    for (const auto &stage : s.layers_->stages()) {
        stage->setBounds(extent);
        stage->setPosition(
            {extent.origin.x + extent.size.width / 2, extent.origin.y + extent.size.height / 2}
        );
    }
    // The backdrop's bounds are the glass's and its margin is the glass filter's: its capture covers the
    // bounds outset by the margin.
    const lightmorph::Rect glassBounds{minX, minY, maxX - minX, maxY - minY};
    const auto &backdrop = s.layers_->backdropStage();
    backdrop->setBounds(glassBounds);
    backdrop->setPosition(
        {glassBounds.origin.x + glassBounds.size.width / 2,
         glassBounds.origin.y + glassBounds.size.height / 2}
    );
    if (auto *backdropLayer = dynamic_cast<lightmorph::BackdropLayer *>(backdrop.get())) {
        backdropLayer->setMarginWidth(sdfBackdropMargin(s.layers_->resolvedGlass()));
    }
    s.contour_.update(
        contourShapes_,
        extent,
        s.smoothness_,
        s.gaussianRadius_,
        s.layers_->resolvedGlass().gradientOvalization
    );
    s.highlightContour_->setFrame(extent);
    s.highlightContour_->setSmoothness(s.smoothness_);
    s.highlightContour_->setGaussianRadius(s.gaussianRadius_);
    s.highlightPortal_->setFrame({0, 0, extent.size.width, extent.size.height});
}
} // namespace morphglass::detail::glass
