// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridCellValueResolver.h"
#include "DataGridSortController.h"
#include "DataGridSortingEventArgs.h"
#include "ShapingHelpers.h"

#include <numeric>

namespace
{
    // One key column's values for every row, read once so comparisons never call back into app code.
    struct KeySnapshot
    {
        std::vector<winrt::IInspectable> values;
        std::vector<winrt::hstring> fallbackKeys;
        std::vector<uint8_t> usesFallbackKey;
        bool descending{ false };
    };
}

DataGridSortController::DataGridSortController(DataGrid& owner, DataGridRowsView& rowsView) noexcept
    : m_owner(owner)
    , m_rowsView(rowsView)
{
}

winrt::SortDirection DataGridSortController::NextDirection(winrt::SortDirection current) noexcept
{
    switch (current)
    {
    case winrt::SortDirection::Ascending:
        return winrt::SortDirection::Descending;
    case winrt::SortDirection::Descending:
        return winrt::SortDirection::None;
    default:
        return winrt::SortDirection::Ascending;
    }
}

void DataGridSortController::RequestSort(winrt::DataGridColumn const& column, bool isAdditive)
{
    // A Sorting handler that starts another sort is refused (HLD re-entrancy row 3).
    if (!column || m_sortingDepth > 0)
    {
        return;
    }

    const auto next = NextDirection(column.SortDirection());
    auto proposed = ProposedKeys(column, next, isAdditive);
    const uint32_t generation = m_rowsView.Generation();

    auto const args = winrt::make<DataGridSortingEventArgs>(column, next, isAdditive);
    {
        ++m_sortingDepth;
        auto restoreDepth = wil::scope_exit([this]() noexcept { --m_sortingDepth; });
        m_owner.RaiseSorting(args);
    }

    if (args.Cancel())
    {
        return;
    }

    // The handler replaced the source or removed the column: the request no longer applies (re-entrancy rows 1, 2).
    if (generation != m_rowsView.Generation() || !IsColumnInGrid(column))
    {
        return;
    }

    m_keys = std::move(proposed);
    m_isGridSorted = !args.Handled();
    if (m_isGridSorted)
    {
        // A handled sort shows the column's SortDirection as the app set it (B-14).
        WriteColumnDirections();
    }

    Reapply();
}

std::vector<DataGridSortKey> DataGridSortController::ProposedKeys(
    winrt::DataGridColumn const& column,
    winrt::SortDirection next,
    bool isAdditive) const
{
    std::vector<DataGridSortKey> keys;
    if (!isAdditive)
    {
        if (next != winrt::SortDirection::None)
        {
            keys.push_back({ winrt::make_weak(column), next });
        }
        return keys;
    }

    // Additive: toggle this column's key in place, or append it as the next key (B-13).
    bool found = false;
    for (auto const& key : m_keys)
    {
        auto const keyColumn = key.column.get();
        if (!keyColumn)
        {
            continue;
        }

        if (keyColumn == column)
        {
            found = true;
            if (next != winrt::SortDirection::None)
            {
                keys.push_back({ key.column, next });
            }
        }
        else
        {
            keys.push_back(key);
        }
    }

    if (!found && next != winrt::SortDirection::None)
    {
        keys.push_back({ winrt::make_weak(column), next });
    }

    return keys;
}

bool DataGridSortController::IsColumnInGrid(winrt::DataGridColumn const& column) const
{
    uint32_t index{};
    return column && m_owner.Columns().IndexOf(column, index);
}

void DataGridSortController::WriteColumnDirections()
{
    // Snapshot first: a SortDirection callback may change Columns.
    std::vector<winrt::DataGridColumn> columns;
    for (auto const& column : m_owner.Columns())
    {
        columns.push_back(column);
    }

    for (auto const& column : columns)
    {
        if (!column)
        {
            continue;
        }

        auto direction = winrt::SortDirection::None;
        for (auto const& key : m_keys)
        {
            if (key.column.get() == column)
            {
                direction = key.direction;
                break;
            }
        }

        if (column.SortDirection() != direction)
        {
            column.SortDirection(direction);
        }
    }
}

bool DataGridSortController::ApplyKeys()
{
    std::vector<std::pair<winrt::DataGridColumn, winrt::SortDirection>> keys;
    for (auto const& key : m_keys)
    {
        auto const column = key.column.get();
        if (column && key.direction != winrt::SortDirection::None && IsColumnInGrid(column))
        {
            keys.emplace_back(column, key.direction);
        }
    }

    if (!m_isGridSorted || keys.empty())
    {
        m_rowsView.ClearPermutation();
        return true;
    }

    auto const view = m_rowsView.SourceView();
    const int32_t count = view ? view.Count() : 0;
    const uint32_t generation = m_rowsView.Generation();

    m_isApplying = true;
    m_sourceChangedWhileApplying = false;
    auto resetApplying = wil::scope_exit([this]() noexcept { m_isApplying = false; });

    std::vector<winrt::IInspectable> items;
    items.reserve(static_cast<size_t>(count));
    for (int32_t index = 0; index < count; ++index)
    {
        items.push_back(view.GetAt(index));
    }

    std::vector<KeySnapshot> snapshots(keys.size());
    for (size_t keyIndex = 0; keyIndex < keys.size(); ++keyIndex)
    {
        auto& snapshot = snapshots[keyIndex];
        snapshot.descending = keys[keyIndex].second == winrt::SortDirection::Descending;
        snapshot.values.reserve(items.size());
        snapshot.fallbackKeys.resize(items.size());
        snapshot.usesFallbackKey.resize(items.size(), 0);

        DataGridCellValueResolver resolver{ keys[keyIndex].first };
        for (size_t row = 0; row < items.size(); ++row)
        {
            auto value = resolver.Resolve(items[row]);
            if (ShapingHelpers::ValueComparer::UsesFallbackKey(value))
            {
                snapshot.fallbackKeys[row] = ShapingHelpers::ValueKey::ToString(value);
                snapshot.usesFallbackKey[row] = 1;
            }
            snapshot.values.push_back(std::move(value));
        }
    }

    // A getter or converter that mutated the source invalidates the snapshot (HLD re-entrancy row 9).
    if (m_sourceChangedWhileApplying || generation != m_rowsView.Generation() || count != (view ? view.Count() : 0))
    {
        return false;
    }

    std::vector<uint32_t> order(items.size());
    std::iota(order.begin(), order.end(), 0u);
    std::stable_sort(order.begin(), order.end(), [&snapshots](uint32_t left, uint32_t right)
    {
        for (auto const& snapshot : snapshots)
        {
            const int result = ShapingHelpers::ValueComparer::Compare(
                snapshot.values[left],
                snapshot.values[right],
                snapshot.usesFallbackKey[left] ? &snapshot.fallbackKeys[left] : nullptr,
                snapshot.usesFallbackKey[right] ? &snapshot.fallbackKeys[right] : nullptr);
            if (result != 0)
            {
                return snapshot.descending ? result > 0 : result < 0;
            }
        }
        return false;
    });

    std::vector<winrt::IInspectable> sorted;
    sorted.reserve(order.size());
    for (const uint32_t index : order)
    {
        sorted.push_back(items[index]);
    }

    m_rowsView.SetPermutation(sorted);
    return true;
}

void DataGridSortController::Reapply()
{
    // One retry covers a source that changed once while keys were read; after that the rows are shown in source
    // order so they always match the source, and the keys stay for the next change.
    if (!ApplyKeys() && !ApplyKeys())
    {
        m_rowsView.ClearPermutation();
    }

    m_owner.OnSortApplied();
}

void DataGridSortController::OnSourceChanged()
{
    if (m_isApplying)
    {
        m_sourceChangedWhileApplying = true;
        return;
    }

    if (m_isGridSorted && !m_keys.empty())
    {
        Reapply();
    }
}

void DataGridSortController::OnColumnsChanged()
{
    const auto previousCount = m_keys.size();
    m_keys.erase(
        std::remove_if(m_keys.begin(), m_keys.end(), [this](DataGridSortKey const& key)
        {
            return !IsColumnInGrid(key.column.get());
        }),
        m_keys.end());

    if (m_keys.size() != previousCount && m_isGridSorted)
    {
        Reapply();
    }
}

void DataGridSortController::Clear()
{
    m_keys.clear();
    m_isGridSorted = false;
    m_rowsView.ClearPermutation();
    m_owner.OnSortApplied();
}

uint32_t DataGridSortController::PriorityOf(winrt::DataGridColumn const& column) const
{
    uint32_t priority = 0;
    for (auto const& key : m_keys)
    {
        auto const keyColumn = key.column.get();
        if (!keyColumn || key.direction == winrt::SortDirection::None)
        {
            continue;
        }

        ++priority;
        if (keyColumn == column)
        {
            return priority;
        }
    }

    return 0;
}
