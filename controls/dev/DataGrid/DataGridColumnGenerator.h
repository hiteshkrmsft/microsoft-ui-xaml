// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

// One public readable property of the item type, in declaration order.
struct DataGridGeneratedProperty
{
    winrt::hstring name;
    bool isBoolean{ false };
};

// Builds the AutoGenerateColumns column set: a DataGridCheckBoxColumn for Boolean properties and a
// DataGridTextColumn otherwise, each with Header = property name and Binding.Path = property name.
// Property discovery is WinRT metadata only (04-hld.md RISK-07); no metadata means no generated columns.
class DataGridColumnGenerator
{
public:
    std::vector<winrt::DataGridColumn> Generate(winrt::IInspectable const& item) const;

    static winrt::DataGridColumn CreateColumn(DataGridGeneratedProperty const& property);

private:
    static std::vector<DataGridGeneratedProperty> TryReadWinRTMetadata(winrt::hstring const& typeName);
};
