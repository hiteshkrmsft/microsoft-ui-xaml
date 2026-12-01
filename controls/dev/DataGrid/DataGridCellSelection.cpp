// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGridCellSelection.h"

void* DataGridCellSelection::IdentityOf(winrt::IInspectable const& value)
{
    if (!value)
    {
        return nullptr;
    }

    return winrt::get_abi(value.as<winrt::Windows::Foundation::IUnknown>());
}

size_t DataGridCellSelection::KeyHash::operator()(Key const& key) const noexcept
{
    const size_t first = std::hash<void*>{}(key.first);
    const size_t second = std::hash<void*>{}(key.second);
    return first ^ (second + 0x9e3779b9 + (first << 6) + (first >> 2));
}

DataGridCellSelection::Key DataGridCellSelection::KeyOf(winrt::IInspectable const& item, winrt::DataGridColumn const& column)
{
    return Key{ IdentityOf(item), IdentityOf(column) };
}

bool DataGridCellSelection::Add(winrt::DataGridCellInfo const& cell)
{
    if (!cell)
    {
        return false;
    }

    auto const item = cell.Item();
    auto const column = cell.Column();
    if (!item || !column)
    {
        return false;
    }

    if (!m_index.emplace(KeyOf(item, column), cell).second)
    {
        return false;
    }

    m_cells.push_back(cell);
    return true;
}

winrt::DataGridCellInfo DataGridCellSelection::Remove(winrt::IInspectable const& item, winrt::DataGridColumn const& column)
{
    auto const found = m_index.find(KeyOf(item, column));
    if (found == m_index.end())
    {
        return nullptr;
    }

    auto const cell = found->second;
    m_index.erase(found);
    m_cells.erase(std::find(m_cells.begin(), m_cells.end(), cell));
    return cell;
}

bool DataGridCellSelection::Contains(winrt::IInspectable const& item, winrt::DataGridColumn const& column) const
{
    return item && column && m_index.find(KeyOf(item, column)) != m_index.end();
}

winrt::DataGridCellInfo DataGridCellSelection::Find(winrt::IInspectable const& item, winrt::DataGridColumn const& column) const
{
    if (!item || !column)
    {
        return nullptr;
    }

    auto const found = m_index.find(KeyOf(item, column));
    return found != m_index.end() ? found->second : nullptr;
}

void DataGridCellSelection::Clear() noexcept
{
    m_index.clear();
    m_cells.clear();
}
