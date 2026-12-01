// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGridColumnGenerator.h"

std::vector<winrt::DataGridColumn> DataGridColumnGenerator::Generate(winrt::IInspectable const& item) const
{
    std::vector<winrt::DataGridColumn> columns;
    if (!item)
    {
        return columns;
    }

    for (auto const& property : TryReadWinRTMetadata(winrt::get_class_name(item)))
    {
        columns.push_back(CreateColumn(property));
    }

    return columns;
}

winrt::DataGridColumn DataGridColumnGenerator::CreateColumn(DataGridGeneratedProperty const& property)
{
    winrt::Binding binding;
    binding.Path(winrt::PropertyPath{ property.name });

    winrt::DataGridBoundColumn column{ nullptr };
    if (property.isBoolean)
    {
        column = winrt::DataGridCheckBoxColumn{};
    }
    else
    {
        column = winrt::DataGridTextColumn{};
    }

    column.Header(winrt::box_value(property.name));
    column.Binding(binding);
    return column;
}

std::vector<DataGridGeneratedProperty> DataGridColumnGenerator::TryReadWinRTMetadata(winrt::hstring const& /*typeName*/)
{
    // The WinMD reader (RoGetMetaDataFile / IMetaDataImport2, 04-hld.md) has no precedent in the Tabular binary
    // and is pending the RISK-07 decision; until it lands, discovery takes the HLD failure path: no columns.
    return {};
}
