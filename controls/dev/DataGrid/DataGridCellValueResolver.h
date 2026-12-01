// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

// Evaluates a bound column's Binding against row items (sort keys, B-45). A probe ContentControl carries the
// column's own Binding, so a value that displays in a cell is the value that sorts, including converters and dotted
// paths (TableView's SortMemberPathResolver pattern). UI-thread affine; one instance per column per pass.
class DataGridCellValueResolver
{
public:
    explicit DataGridCellValueResolver(winrt::DataGridColumn const& column)
    {
        auto const boundColumn = column ? column.try_as<winrt::DataGridBoundColumn>() : nullptr;
        if (auto const binding = boundColumn ? boundColumn.Binding() : nullptr)
        {
            m_probe = winrt::ContentControl{};
            winrt::BindingOperations::SetBinding(m_probe, winrt::ContentControl::ContentProperty(), binding);
        }
    }

    // A column without a Binding has no value for any row (api-pack.md: not sortable by the grid).
    bool HasBinding() const noexcept { return static_cast<bool>(m_probe); }

    // App getters and converters run inside the binding engine; anything that escapes it propagates to the caller.
    winrt::IInspectable Resolve(winrt::IInspectable const& item)
    {
        if (!m_probe || !item)
        {
            return nullptr;
        }

        m_probe.DataContext(item);
        return m_probe.Content();
    }

private:
    winrt::ContentControl m_probe{ nullptr };
};
