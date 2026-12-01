// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGridColumnLayout.h"

double DataGridColumnLayout::Clamp(double value, double minWidth, double maxWidth) noexcept
{
    // MaxWidth below MinWidth is honored as MinWidth (05-lld.md "Dependency properties").
    const double lower = std::isfinite(minWidth) && minWidth > 0.0 ? minWidth : 0.0;
    const double upper = std::max(lower, maxWidth);
    const double candidate = std::isfinite(value) ? value : lower;
    return std::max(lower, std::min(candidate, upper));
}

bool DataGridColumnLayout::Resolve(std::vector<DataGridColumnSpec> const& specs, double availableWidth)
{
    std::vector<double> widths(specs.size(), 0.0);
    std::vector<bool> isStar(specs.size(), false);

    // Without a finite width there is nothing to share, so Star sizes like Auto.
    const bool canResolveStars = std::isfinite(availableWidth) && availableWidth > 0.0;
    double fixedTotal = 0.0;
    double starTotal = 0.0;

    for (size_t index = 0; index < specs.size(); ++index)
    {
        auto const& spec = specs[index];
        if (spec.width.GridUnitType == winrt::GridUnitType::Pixel)
        {
            widths[index] = Clamp(spec.width.Value, spec.minWidth, spec.maxWidth);
            fixedTotal += widths[index];
        }
        else if (spec.width.GridUnitType == winrt::GridUnitType::Star && canResolveStars)
        {
            isStar[index] = true;
            starTotal += std::max(0.0, spec.width.Value);
        }
        else
        {
            widths[index] = Clamp(spec.autoWidth, spec.minWidth, spec.maxWidth);
            fixedTotal += widths[index];
        }
    }

    const double remaining = std::max(0.0, (canResolveStars ? availableWidth : 0.0) - fixedTotal);
    for (size_t index = 0; index < specs.size(); ++index)
    {
        if (isStar[index])
        {
            auto const& spec = specs[index];
            const double share = starTotal > 0.0 ? remaining * std::max(0.0, spec.width.Value) / starTotal : 0.0;
            widths[index] = Clamp(share, spec.minWidth, spec.maxWidth);
        }
    }

    bool changed = widths.size() != m_widths.size();
    for (size_t index = 0; !changed && index < widths.size(); ++index)
    {
        changed = std::abs(widths[index] - m_widths[index]) > 0.01;
    }

    m_widths = std::move(widths);
    m_offsets.resize(m_widths.size());
    double offset = 0.0;
    for (size_t index = 0; index < m_widths.size(); ++index)
    {
        m_offsets[index] = offset;
        offset += m_widths[index];
    }

    return changed;
}

double DataGridColumnLayout::WidthOf(size_t index) const noexcept
{
    return index < m_widths.size() ? m_widths[index] : 0.0;
}

double DataGridColumnLayout::OffsetOf(size_t index) const noexcept
{
    return index < m_offsets.size() ? m_offsets[index] : TotalWidth();
}

double DataGridColumnLayout::FrozenWidth(size_t frozenCount) const noexcept
{
    const size_t count = std::min(frozenCount, m_widths.size());
    return count == 0 ? 0.0 : m_offsets[count - 1] + m_widths[count - 1];
}

double DataGridColumnLayout::TotalWidth() const noexcept
{
    return m_widths.empty() ? 0.0 : m_offsets.back() + m_widths.back();
}

std::pair<int32_t, int32_t> DataGridColumnLayout::VisibleRange(size_t frozenCount, double horizontalOffset, double viewportWidth) const noexcept
{
    const auto count = static_cast<int32_t>(m_widths.size());
    const auto frozen = static_cast<int32_t>(std::min(frozenCount, m_widths.size()));
    if (frozen >= count)
    {
        return { count, count - 1 };
    }

    if (!std::isfinite(viewportWidth))
    {
        return { frozen, count - 1 };
    }

    // Scrolling columns are laid out after the frozen block, so compare in that panel's coordinates.
    const double frozenWidth = FrozenWidth(static_cast<size_t>(frozen));
    const double start = std::max(0.0, horizontalOffset);
    const double end = start + std::max(0.0, viewportWidth - frozenWidth);

    int32_t first = count;
    int32_t last = frozen - 1;
    for (int32_t index = frozen; index < count; ++index)
    {
        const double left = m_offsets[static_cast<size_t>(index)] - frozenWidth;
        const double right = left + m_widths[static_cast<size_t>(index)];
        if (right > start && left < end)
        {
            first = std::min(first, index);
            last = index;
        }
    }

    if (first > last)
    {
        return { frozen, frozen - 1 };
    }

    return { std::max(frozen, first - 1), std::min(count - 1, last + 1) };
}
