// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include <algorithm>

// Inputs for one column, read from the DataGridColumn DPs by DataGrid before each resolve.
struct DataGridColumnSpec
{
    winrt::GridLength width{ 1.0, winrt::GridUnitType::Auto };
    double minWidth{ 0.0 };
    double maxWidth{ std::numeric_limits<double>::infinity() };
    // Desired width of the header and the realized cells; only used by Auto (and unresolvable Star) columns.
    double autoWidth{ 0.0 };
};

// Resolves column widths and offsets (DIP) and answers which scrolling columns intersect the viewport.
// Frozen columns are the leading `frozenCount` columns; they are always realized and never scroll.
class DataGridColumnLayout
{
public:
    // Returns true when the column count or any resolved width changed.
    bool Resolve(std::vector<DataGridColumnSpec> const& specs, double availableWidth);

    size_t Count() const noexcept { return m_widths.size(); }
    double WidthOf(size_t index) const noexcept;
    double OffsetOf(size_t index) const noexcept;
    double FrozenWidth(size_t frozenCount) const noexcept;
    double TotalWidth() const noexcept;

    // Inclusive [first, last] range of non-frozen columns to realize for a horizontal offset and viewport width,
    // with one column of slack on each side. Empty when first > last.
    std::pair<int32_t, int32_t> VisibleRange(size_t frozenCount, double horizontalOffset, double viewportWidth) const noexcept;

private:
    static double Clamp(double value, double minWidth, double maxWidth) noexcept;

    std::vector<double> m_widths;
    std::vector<double> m_offsets;
};
