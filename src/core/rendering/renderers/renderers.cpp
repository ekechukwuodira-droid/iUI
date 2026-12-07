// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
#include "iui/core/rendering/renderers/renderers.hpp"
#include <algorithm>

namespace iui {

void RendererRegistry::register_renderer(std::shared_ptr<IControlRenderer> renderer) {
    if (renderer) renderers_.push_back(std::move(renderer));
}

bool RendererRegistry::try_render(Visual& visual, DisplayList& list, const Matrix& transform) const {
    for (const auto& r : renderers_) {
        if (r && r->can_render(visual)) {
            r->render(visual, list, transform);
            return true;
        }
    }
    return false;
}

void DisplayListBuilder::render(Visual& root, DisplayList& list) {
    list.clear();
    visit(root, list, Matrix::identity());
}

void DisplayListBuilder::visit(Visual& v, DisplayList& list, const Matrix& parent) {
    if (!v.visible() || v.opacity() <= 0.f) return;
    Matrix m = v.render_transform().then(parent);

    bool clipped = v.clip_to_bounds();
    if (clipped) {
        DrawingContext cdc(list, m);
        cdc.push_clip(v.bounds());
    }
    bool layered = v.opacity() < 1.f;
    if (layered) {
        DrawingContext ldc(list, m);
        ldc.push_opacity(v.opacity());
    }

    if (!registry_.try_render(v, list, m)) {
        DrawingContext dc(list, m);
        v.render(dc);
        dc.finish();
    }

    std::vector<Visual*> order;
    order.reserve(v.children().size());
    for (const auto& c : v.children()) order.push_back(c.get());
    std::stable_sort(order.begin(), order.end(), [](Visual* a, Visual* b) { return a->z_index() < b->z_index(); });
    for (Visual* c : order) visit(*c, list, m);

    if (layered) {
        DrawCommand pop; pop.kind = DrawKind::PopLayer; list.add(std::move(pop));
    }
    if (clipped) {
        DrawCommand pop; pop.kind = DrawKind::PopClip; list.add(std::move(pop));
    }
}

} // namespace iui
