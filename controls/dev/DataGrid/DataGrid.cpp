// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridAutomationPeer.h"
#include "DataGridColumn.h"
#include "DataGridColumnHeader.h"
#include "DataGrid.properties.cpp"

namespace
{
    constexpr float c_unboundedClipExtent{ 1.0e6f };

    // Stand-in for the private DataGridCell primitive. A stock ContentControl has no automation peer, so the focused
    // cell would be missing from the UIA tree and Grid.GetItem could only hand out an unparented peer. Owning its
    // peer lets framework peer discovery (row children, focus events) and Grid.GetItem return the same element.
    class DataGridCellElement :
        public ReferenceTracker<DataGridCellElement, winrt::Microsoft::UI::Xaml::Controls::ContentControlT, winrt::composable>
    {
    public:
        static winrt::ContentControl Create()
        {
            return winrt::make<DataGridCellElement>().as<winrt::ContentControl>();
        }

        winrt::hstring GetRuntimeClassName() const
        {
            return winrt::hstring_name_of<winrt::ContentControl>();
        }

        winrt::AutomationPeer OnCreateAutomationPeer()
        {
            return winrt::FrameworkElementAutomationPeer(get_strong().as<winrt::FrameworkElement>());
        }
    };

    // The cell's accessible name follows its displayed value; a fresh Binding mirrors the column's so the app's
    // Binding object is never shared between targets.
    void BindCellAutomationName(const winrt::FrameworkElement& cell, const winrt::BindingBase& columnBinding)
    {
        auto const binding = columnBinding.try_as<winrt::Binding>();
        if (!binding)
        {
            return;
        }

        winrt::Binding nameBinding;
        if (auto const path = binding.Path())
        {
            nameBinding.Path(path);
        }
        if (auto const source = binding.Source())
        {
            nameBinding.Source(source);
        }
        if (auto const relativeSource = binding.RelativeSource())
        {
            nameBinding.RelativeSource(relativeSource);
        }
        if (!binding.ElementName().empty())
        {
            nameBinding.ElementName(binding.ElementName());
        }
        if (auto const converter = binding.Converter())
        {
            nameBinding.Converter(converter);
            nameBinding.ConverterParameter(binding.ConverterParameter());
            nameBinding.ConverterLanguage(binding.ConverterLanguage());
        }
        nameBinding.Mode(winrt::BindingMode::OneWay);
        winrt::BindingOperations::SetBinding(cell, winrt::AutomationProperties::NameProperty(), nameBinding);
    }

    winrt::Size UnboundedSize()
    {
        return winrt::Size{ std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity() };
    }

    winrt::hstring HeaderText(const winrt::IInspectable& header)
    {
        if (!header)
        {
            return {};
        }

        if (auto const text = header.try_as<winrt::IReference<winrt::hstring>>())
        {
            return text.Value();
        }

        if (auto const stringable = header.try_as<winrt::IStringable>())
        {
            return stringable.ToString();
        }

        return {};
    }

    int32_t ColumnIndexOf(const winrt::IInspectable& element)
    {
        auto const frameworkElement = element.try_as<winrt::FrameworkElement>();
        return frameworkElement ? winrt::unbox_value_or<int32_t>(frameworkElement.Tag(), -1) : -1;
    }

    // A row element is a Button whose content is the [frozen | scrolling] cells Grid.
    winrt::Grid RowPanelOf(const winrt::IInspectable& rowElement)
    {
        if (auto const contentControl = rowElement.try_as<winrt::ContentControl>())
        {
            return contentControl.Content().try_as<winrt::Grid>();
        }

        return rowElement.try_as<winrt::Grid>();
    }

    void ResetColumnDefinitions(const winrt::Grid& panel, int32_t count)
    {
        auto const definitions = panel.ColumnDefinitions();
        definitions.Clear();
        for (int32_t index = 0; index < count; ++index)
        {
            definitions.Append(winrt::ColumnDefinition{});
        }
    }

    // Hides everything left of `offset` in the element's own coordinates: scrolled content never draws
    // under the frozen block or outside the leading edge.
    void SetLeadingClip(const winrt::UIElement& element, double offset)
    {
        auto clip = element.Clip();
        if (!clip)
        {
            clip = winrt::RectangleGeometry{};
            element.Clip(clip);
        }

        clip.Rect(winrt::Rect{ static_cast<float>(offset), 0.0f, c_unboundedClipExtent, c_unboundedClipExtent });
    }

    void SetTranslateX(const winrt::UIElement& element, double x)
    {
        auto transform = element.RenderTransform().try_as<winrt::TranslateTransform>();
        if (!transform)
        {
            transform = winrt::TranslateTransform{};
            element.RenderTransform(transform);
        }

        transform.X(x);
    }
}

DataGrid::DataGrid()
{
    SetDefaultStyleKey(this);

    m_isEnabledChangedRevoker = IsEnabledChanged(winrt::auto_revoke, { this, &DataGrid::OnIsEnabledChanged });
    m_columnsVectorChangedRevoker = m_columns.VectorChanged(winrt::auto_revoke, { this, &DataGrid::OnColumnsVectorChanged });
    m_loadedRevoker = Loaded(winrt::auto_revoke, { this, &DataGrid::OnLoaded });
    m_unloadedRevoker = Unloaded(winrt::auto_revoke, { this, &DataGrid::OnUnloaded });
    m_checkGlyphConverter.set(winrt::make<DataGridCheckGlyphConverter>());

    // Tunneling, so navigation keys are resolved before the row Buttons and PART_ScrollViewer see them.
    m_previewKeyDownRevoker = PreviewKeyDown(winrt::auto_revoke, { this, &DataGrid::OnPreviewKeyDownHandler });
    // handledEventsToo: hands Enter/Escape back to the app after the row Button stand-in let them pass. The handler
    // lives on this element, so it never outlives the grid.
    AddHandler(
        winrt::UIElement::KeyDownEvent(),
        winrt::box_value(winrt::KeyEventHandler{ this, &DataGrid::OnKeyDownAfterDescendants }),
        true /* handledEventsToo */);
}

void DataGrid::UnhookTemplateParts()
{
    m_scrollViewerViewChangingRevoker.revoke();
    m_scrollViewerViewChangedRevoker.revoke();
    m_repeaterElementPreparedRevoker.revoke();
    m_repeaterElementClearingRevoker.revoke();
    m_clearingRow = nullptr;
    m_rootGettingFocusRevoker.revoke();

    if (auto const repeater = m_rowsRepeater.get())
    {
        repeater.ItemsSource(nullptr);
        repeater.ItemTemplate(nullptr);
    }

    // Remove only the panels this control added; a custom template may own other children.
    if (auto const presenter = m_columnHeadersPresenter.get())
    {
        auto const children = presenter.Children();
        for (auto const& panel : { m_frozenHeadersPanel.get(), m_scrollingHeadersPanel.get() })
        {
            uint32_t index{};
            if (panel && children.IndexOf(panel, index))
            {
                children.RemoveAt(index);
            }
        }
    }

    m_frozenHeadersPanel.set(nullptr);
    m_scrollingHeadersPanel.set(nullptr);
    m_headerClickRevokers.clear();
    m_headerKeyDownRevokers.clear();
    m_headerElements.clear();
    m_columnHeaderStyle.set(nullptr);
    m_rowClickRevokers.clear();
    m_rowLostFocusRevokers.clear();
    m_rowStyle.set(nullptr);
    m_cellSelectedStyle.set(nullptr);
    m_rowFactory.set(nullptr);

    m_root.set(nullptr);
    m_columnHeadersHost.set(nullptr);
    m_columnHeadersPresenter.set(nullptr);
    m_scrollViewer.set(nullptr);
    m_rowsRepeater.set(nullptr);
    m_frozenEdgeDivider.set(nullptr);
}

void DataGrid::OnApplyTemplate()
{
    UnhookTemplateParts();

    __super::OnApplyTemplate();

    // Every part is optional: a re-templated grid with none of them must still construct and lay out.
    winrt::IControlProtected controlProtected = *this;
    m_root.set(GetTemplateChildT<winrt::FrameworkElement>(c_rootName, controlProtected));
    m_columnHeadersHost.set(GetTemplateChildT<winrt::Border>(c_columnHeadersHostName, controlProtected));
    m_columnHeadersPresenter.set(GetTemplateChildT<winrt::Panel>(c_columnHeadersPresenterName, controlProtected));
    m_scrollViewer.set(GetTemplateChildT<winrt::ScrollViewer>(c_scrollViewerName, controlProtected));
    m_rowsRepeater.set(GetTemplateChildT<winrt::ItemsRepeater>(c_rowsRepeaterName, controlProtected));
    m_frozenEdgeDivider.set(GetTemplateChildT<winrt::UIElement>(c_frozenEdgeDividerName, controlProtected));

    // Optional: a custom template without the header or row style gets stock Button headers and rows.
    if (auto const root = m_root.get())
    {
        // Tab, Shift+Tab and XY entry land on the current cell (05-lld.md "Keyboard handling").
        m_rootGettingFocusRevoker = root.GettingFocus(winrt::auto_revoke, { this, &DataGrid::OnRootGettingFocus });

        auto const resources = root.Resources();
        auto const headerKey = winrt::box_value(winrt::hstring{ c_columnHeaderStyleKey });
        if (resources && resources.HasKey(headerKey))
        {
            m_columnHeaderStyle.set(resources.Lookup(headerKey).try_as<winrt::Style>());
        }

        auto const rowKey = winrt::box_value(winrt::hstring{ c_rowStyleKey });
        if (resources && resources.HasKey(rowKey))
        {
            m_rowStyle.set(resources.Lookup(rowKey).try_as<winrt::Style>());
        }

        // Optional: without it a selected cell (SelectionUnit=Cell) has no selected look.
        auto const cellSelectedKey = winrt::box_value(winrt::hstring{ c_cellSelectedStyleKey });
        if (resources && resources.HasKey(cellSelectedKey))
        {
            m_cellSelectedStyle.set(resources.Lookup(cellSelectedKey).try_as<winrt::Style>());
        }
    }

    if (auto const presenter = m_columnHeadersPresenter.get())
    {
        winrt::StackPanel frozenHeaders;
        frozenHeaders.Orientation(winrt::Orientation::Horizontal);
        winrt::StackPanel scrollingHeaders;
        scrollingHeaders.Orientation(winrt::Orientation::Horizontal);
        presenter.Children().Append(frozenHeaders);
        presenter.Children().Append(scrollingHeaders);
        m_frozenHeadersPanel.set(frozenHeaders);
        m_scrollingHeadersPanel.set(scrollingHeaders);
    }

    m_horizontalOffset = 0.0;
    if (auto const scrollViewer = m_scrollViewer.get())
    {
        m_horizontalOffset = scrollViewer.HorizontalOffset();
        m_scrollViewerViewChangingRevoker = scrollViewer.ViewChanging(winrt::auto_revoke, { this, &DataGrid::OnScrollViewerViewChanging });
        m_scrollViewerViewChangedRevoker = scrollViewer.ViewChanged(winrt::auto_revoke, { this, &DataGrid::OnScrollViewerViewChanged });
    }

    ++m_columnsVersion;
    RebuildColumnHeaders();

    if (auto const repeater = m_rowsRepeater.get())
    {
        m_rowFactory.set(winrt::make<DataGridRowFactory>(*this));
        repeater.ItemTemplate(m_rowFactory.get());
        m_repeaterElementPreparedRevoker = repeater.ElementPrepared(winrt::auto_revoke, { this, &DataGrid::OnRepeaterElementPrepared });
        m_repeaterElementClearingRevoker = repeater.ElementClearing(winrt::auto_revoke, { this, &DataGrid::OnRepeaterElementClearing });
        AttachRowsSource();
    }

    UpdateFrozenEdgeDivider();
    UpdateVisualState(false /* useTransitions */);
}

void DataGrid::UpdateVisualState(bool useTransitions)
{
    winrt::VisualStateManager::GoToState(*this, IsEnabled() ? L"Normal" : L"Disabled", useTransitions);

    const bool hasFrozenColumns = FrozenColumnCount() > 0 && m_columns.Size() > 0;
    winrt::VisualStateManager::GoToState(*this, hasFrozenColumns ? L"FrozenColumns" : L"NoFrozenColumns", useTransitions);
}

void DataGrid::OnIsEnabledChanged(const winrt::IInspectable& /*sender*/, const winrt::DependencyPropertyChangedEventArgs& /*args*/)
{
    UpdateVisualState(true /* useTransitions */);
}

void DataGrid::OnColumnsVectorChanged(const winrt::IObservableVector<winrt::DataGridColumn>& /*sender*/, const winrt::IVectorChangedEventArgs& /*args*/)
{
    OnColumnsChanged();
}

void DataGrid::OnColumnsChanged()
{
    ++m_columnsVersion;
    m_autoCellWidths.assign(m_columns.Size(), 0.0);
    SubscribeToColumns();
    RebuildColumnHeaders();
    m_sortController.OnColumnsChanged();
    m_selectionController.OnColumnsChanged();
    if (ResolveColumnWidths(m_lastAvailableWidth))
    {
        ++m_widthsVersion;
    }
    UpdateColumnHeaderWidths();
    SyncAllRowElements();
    UpdateFrozenEdgeDivider();
    UpdateVisualState(true /* useTransitions */);
    InvalidateMeasure();
}

void DataGrid::SubscribeToColumns()
{
    m_columnPropertyRevokers.clear();
    for (auto const& column : m_columns)
    {
        if (!column)
        {
            continue;
        }

        for (auto const& property : {
            winrt::DataGridColumn::HeaderProperty(),
            winrt::DataGridColumn::WidthProperty(),
            winrt::DataGridColumn::MinWidthProperty(),
            winrt::DataGridColumn::MaxWidthProperty(),
            winrt::DataGridColumn::SortDirectionProperty(),
            winrt::DataGridColumn::CanUserSortProperty() })
        {
            m_columnPropertyRevokers.push_back(RegisterPropertyChanged(column, property, { this, &DataGrid::OnColumnPropertyChanged }));
        }
    }
}

void DataGrid::OnColumnPropertyChanged(const winrt::DependencyObject& sender, const winrt::DependencyProperty& property)
{
    uint32_t index{};
    auto const column = sender.try_as<winrt::DataGridColumn>();
    const bool isColumnInGrid = column && m_columns.IndexOf(column, index);

    // Sort state only drives the glyph and ItemStatus; it never re-sorts or re-measures.
    if (property == winrt::DataGridColumn::SortDirectionProperty() || property == winrt::DataGridColumn::CanUserSortProperty())
    {
        if (isColumnInGrid)
        {
            RefreshColumnHeaderSortState(index);
        }
        return;
    }

    if (property == winrt::DataGridColumn::HeaderProperty())
    {
        if (isColumnInGrid && index < m_headerElements.size())
        {
            DataGridColumnHeaderHelpers::SetText(m_headerElements[index], HeaderText(column.Header()));
        }
    }

    // Header text feeds Auto widths; Width, MinWidth and MaxWidth feed every width.
    InvalidateMeasure();
}

int32_t DataGrid::EffectiveFrozenColumnCount()
{
    // A count above Columns.Size is clamped rather than rejected (05-lld.md "Error handling").
    return std::clamp(FrozenColumnCount(), 0, static_cast<int32_t>(m_columns.Size()));
}

bool DataGrid::ResolveColumnWidths(double availableWidth)
{
    const uint32_t count = m_columns.Size();
    m_autoCellWidths.resize(count, 0.0);

    std::vector<DataGridColumnSpec> specs;
    specs.reserve(count);
    for (uint32_t index = 0; index < count; ++index)
    {
        DataGridColumnSpec spec;
        if (auto const column = m_columns.GetAt(index))
        {
            spec.width = column.Width();
            spec.minWidth = column.MinWidth();
            spec.maxWidth = column.MaxWidth();
            if (spec.width.GridUnitType != winrt::GridUnitType::Pixel)
            {
                double headerWidth = 0.0;
                if (index < m_headerElements.size())
                {
                    headerWidth = DataGridColumnHeaderHelpers::MeasureContentWidth(m_headerElements[index]);
                }
                spec.autoWidth = std::max(headerWidth, m_autoCellWidths[index]);
            }
        }
        specs.push_back(spec);
    }

    return m_columnLayout.Resolve(specs, availableWidth);
}

void DataGrid::UpdateColumnActualWidths()
{
    const auto count = std::min(static_cast<size_t>(m_columns.Size()), m_columnLayout.Count());
    for (size_t index = 0; index < count; ++index)
    {
        if (auto const column = m_columns.GetAt(static_cast<uint32_t>(index)))
        {
            const double width = m_columnLayout.WidthOf(index);
            // Published only on a whole-DIP change so sub-pixel layout noise never raises change callbacks.
            if (std::abs(column.ActualWidth() - width) >= 1.0)
            {
                winrt::get_self<DataGridColumn>(column)->ActualWidth(width);
            }
        }
    }
}

double DataGrid::ViewportWidth() const
{
    if (auto const scrollViewer = m_scrollViewer.get())
    {
        const double viewportWidth = scrollViewer.ViewportWidth();
        if (viewportWidth > 0.0)
        {
            return viewportWidth;
        }
    }

    // Before the first arrange the viewport is unknown; the measured width bounds it, otherwise realize everything.
    return std::isfinite(m_lastAvailableWidth) && m_lastAvailableWidth > 0.0 ?
        m_lastAvailableWidth :
        std::numeric_limits<double>::infinity();
}

std::pair<int32_t, int32_t> DataGrid::VisibleScrollingRange()
{
    return m_columnLayout.VisibleRange(static_cast<size_t>(EffectiveFrozenColumnCount()), m_horizontalOffset, ViewportWidth());
}

void DataGrid::UpdateFrozenEdgeDivider()
{
    if (auto const divider = m_frozenEdgeDivider.get())
    {
        const int32_t frozenCount = EffectiveFrozenColumnCount();
        divider.Visibility(frozenCount > 0 ? winrt::Visibility::Visible : winrt::Visibility::Collapsed);
        SetTranslateX(divider, m_columnLayout.FrozenWidth(static_cast<size_t>(frozenCount)));
    }
}

void DataGrid::RebuildColumnHeaders()
{
    m_headerClickRevokers.clear();
    m_headerKeyDownRevokers.clear();
    m_headerElements.clear();

    auto const frozenPanel = m_frozenHeadersPanel.get();
    auto const scrollingPanel = m_scrollingHeadersPanel.get();
    if (!frozenPanel || !scrollingPanel)
    {
        return;
    }

    frozenPanel.Children().Clear();
    scrollingPanel.Children().Clear();

    const int32_t frozenCount = EffectiveFrozenColumnCount();
    const auto count = static_cast<int32_t>(m_columns.Size());
    for (int32_t index = 0; index < count; ++index)
    {
        auto const header = CreateColumnHeaderElement(m_columns.GetAt(static_cast<uint32_t>(index)), index);
        m_headerElements.push_back(header);
        if (auto const button = header.try_as<winrt::ButtonBase>())
        {
            m_headerClickRevokers.push_back(button.Click(winrt::auto_revoke, { this, &DataGrid::OnColumnHeaderClick }));
        }
        m_headerKeyDownRevokers.push_back(header.KeyDown(winrt::auto_revoke, { this, &DataGrid::OnColumnHeaderKeyDown }));
        (index < frozenCount ? frozenPanel : scrollingPanel).Children().Append(header);
    }

    UpdateColumnHeaderWidths();
    RefreshColumnHeaderSortStates();
    SetTranslateX(scrollingPanel, -m_horizontalOffset);
    SetLeadingClip(scrollingPanel, m_horizontalOffset);
}

void DataGrid::UpdateColumnHeaderWidths()
{
    if (m_columnLayout.Count() != m_headerElements.size())
    {
        return;
    }

    for (size_t index = 0; index < m_headerElements.size(); ++index)
    {
        m_headerElements[index].Width(m_columnLayout.WidthOf(index));
    }
}

winrt::FrameworkElement DataGrid::CreateColumnHeaderElement(const winrt::DataGridColumn& column, int32_t columnIndex)
{
    return DataGridColumnHeaderHelpers::Create(
        column ? HeaderText(column.Header()) : winrt::hstring{},
        columnIndex,
        m_columnHeaderStyle.get());
}

winrt::UIElement DataGrid::CreateRowElement()
{
    // Row = [frozen cells | scrolling cells]. The frozen block is translated by the horizontal offset so it
    // stays at the leading edge; the scrolling block is clipped where the frozen block covers it.
    winrt::Grid row;
    row.MinHeight(c_rowMinHeight);
    row.ColumnDefinitions().Append(winrt::ColumnDefinition{});
    row.ColumnDefinitions().Append(winrt::ColumnDefinition{});

    winrt::Grid frozenPanel;
    frozenPanel.RenderTransform(winrt::TranslateTransform{});
    winrt::Canvas::SetZIndex(frozenPanel, 1);

    winrt::Grid scrollingPanel;
    winrt::Grid::SetColumn(scrollingPanel, 1);

    row.Children().Append(frozenPanel);
    row.Children().Append(scrollingPanel);

    // Sees a focused cell's keys before the row Button does; rows are pooled for the grid's lifetime and never shared,
    // so the grid is captured weakly instead of keeping a revoker per row.
    auto const weakThis = get_weak();
    row.AddHandler(
        winrt::UIElement::KeyDownEvent(),
        winrt::box_value(winrt::KeyEventHandler(
            [weakThis](winrt::IInspectable const&, winrt::KeyRoutedEventArgs const& args)
            {
                if (auto const strongThis = weakThis.get())
                {
                    strongThis->OnRowCellsKeyDown(args);
                }
            })),
        false /* handledEventsToo */);

    // The row is a focusable Button until the private DataGridRow primitive exists: Click covers mouse, touch,
    // pen, Space/Enter and UIA Invoke, and its peer is the row element under PART_RowsRepeater's peer.
    winrt::Button rowElement;
    if (auto const style = m_rowStyle.get())
    {
        rowElement.Style(style);
    }
    rowElement.Content(row);
    HookRowSelectionInput(rowElement);
    return rowElement;
}

void DataGrid::SyncRowElement(const winrt::UIElement& rowElement)
{
    auto const row = RowPanelOf(rowElement);
    if (!row || row.Children().Size() != 2)
    {
        return;
    }

    auto const frozenPanel = row.Children().GetAt(0).try_as<winrt::Grid>();
    auto const scrollingPanel = row.Children().GetAt(1).try_as<winrt::Grid>();
    if (!frozenPanel || !scrollingPanel)
    {
        return;
    }

    if (m_columnLayout.Count() != m_columns.Size() && ResolveColumnWidths(m_lastAvailableWidth))
    {
        ++m_widthsVersion;
        UpdateColumnHeaderWidths();
    }

    const auto count = static_cast<int32_t>(m_columnLayout.Count());
    const int32_t frozenCount = std::min(EffectiveFrozenColumnCount(), count);
    const uint64_t stamp = (static_cast<uint64_t>(m_columnsVersion) << 32) | m_widthsVersion;
    const uint64_t previousStamp = winrt::unbox_value_or<uint64_t>(row.Tag(), 0);

    if ((previousStamp >> 32) != m_columnsVersion)
    {
        frozenPanel.Children().Clear();
        scrollingPanel.Children().Clear();
        ResetColumnDefinitions(frozenPanel, frozenCount);
        ResetColumnDefinitions(scrollingPanel, count - frozenCount);
    }

    if (previousStamp != stamp)
    {
        const double frozenWidth = m_columnLayout.FrozenWidth(static_cast<size_t>(frozenCount));
        auto const rowDefinitions = row.ColumnDefinitions();
        rowDefinitions.GetAt(0).Width(winrt::GridLength{ frozenWidth, winrt::GridUnitType::Pixel });
        rowDefinitions.GetAt(1).Width(winrt::GridLength{ m_columnLayout.TotalWidth() - frozenWidth, winrt::GridUnitType::Pixel });

        auto const frozenDefinitions = frozenPanel.ColumnDefinitions();
        auto const scrollingDefinitions = scrollingPanel.ColumnDefinitions();
        for (int32_t index = 0; index < count; ++index)
        {
            const winrt::GridLength width{ m_columnLayout.WidthOf(static_cast<size_t>(index)), winrt::GridUnitType::Pixel };
            if (index < frozenCount)
            {
                frozenDefinitions.GetAt(static_cast<uint32_t>(index)).Width(width);
            }
            else
            {
                scrollingDefinitions.GetAt(static_cast<uint32_t>(index - frozenCount)).Width(width);
            }
        }

        row.Tag(winrt::box_value(stamp));
    }

    SyncCells(frozenPanel, 0, frozenCount - 1, 0);
    const auto range = VisibleScrollingRange();
    SyncCells(scrollingPanel, range.first, std::min(range.second, count - 1), frozenCount);
    ApplyHorizontalOffsetToRow(row);
    // Cells realized by a horizontal scroll take the selection look of their (item, column).
    UpdateRowSelectionVisual(rowElement);
}

void DataGrid::SyncCells(const winrt::Grid& panel, int32_t first, int32_t last, int32_t panelStart)
{
    // Column virtualization: keep cells for [first, last] only, create the missing ones.
    auto const children = panel.Children();
    std::vector<bool> realized(last >= first ? static_cast<size_t>(last - first + 1) : 0, false);
    for (auto index = static_cast<int32_t>(children.Size()) - 1; index >= 0; --index)
    {
        const int32_t columnIndex = ColumnIndexOf(children.GetAt(static_cast<uint32_t>(index)));
        if (columnIndex < first || columnIndex > last || realized[static_cast<size_t>(columnIndex - first)])
        {
            children.RemoveAt(static_cast<uint32_t>(index));
        }
        else
        {
            realized[static_cast<size_t>(columnIndex - first)] = true;
        }
    }

    for (int32_t columnIndex = first; columnIndex <= last; ++columnIndex)
    {
        if (!realized[static_cast<size_t>(columnIndex - first)] && columnIndex < static_cast<int32_t>(m_columns.Size()))
        {
            children.Append(CreateCellElement(m_columns.GetAt(static_cast<uint32_t>(columnIndex)), columnIndex, columnIndex - panelStart));
        }
    }
}

winrt::FrameworkElement DataGrid::CreateCellElement(const winrt::DataGridColumn& column, int32_t columnIndex, int32_t panelColumn)
{
    // The cell is a focus target for the keyboard navigator and UIA Grid.GetItem (B-23..B-32) until the private
    // DataGridCell primitive exists; the Border inside carries padding and the selected look.
    auto const cell = DataGridCellElement::Create();
    cell.IsTabStop(true);
    cell.UseSystemFocusVisuals(true);
    cell.HorizontalContentAlignment(winrt::HorizontalAlignment::Stretch);
    cell.VerticalContentAlignment(winrt::VerticalAlignment::Stretch);
    cell.Tag(winrt::box_value(columnIndex));
    winrt::Grid::SetColumn(cell, panelColumn);

    winrt::Border cellVisual;
    cellVisual.Padding(winrt::Thickness{ c_cellHorizontalPadding, 0.0, c_cellHorizontalPadding, 0.0 });
    // Reserved for the selected cell's border (DataGridCellSelectedStyle), so selecting never shifts the content.
    cellVisual.BorderThickness(winrt::Thickness{ 1.0, 1.0, 1.0, 1.0 });
    cell.Content(cellVisual);

    // Cells bind to the row's DataContext (set by the repeater), so INotifyPropertyChanged updates flow through.
    if (auto const checkBoxColumn = column.try_as<winrt::DataGridCheckBoxColumn>())
    {
        winrt::FontIcon glyph;
        glyph.FontSize(c_checkGlyphSize);
        glyph.HorizontalAlignment(winrt::HorizontalAlignment::Left);
        glyph.VerticalAlignment(winrt::VerticalAlignment::Center);
        glyph.Glyph(DataGridCheckGlyphConverter::GlyphFor(nullptr));
        if (auto const binding = checkBoxColumn.Binding().try_as<winrt::Binding>())
        {
            // The app's Binding cannot carry our converter, so mirror its source and path into a OneWay glyph binding.
            winrt::Binding glyphBinding;
            if (auto const path = binding.Path())
            {
                glyphBinding.Path(path);
            }
            if (auto const source = binding.Source())
            {
                glyphBinding.Source(source);
            }
            if (auto const relativeSource = binding.RelativeSource())
            {
                glyphBinding.RelativeSource(relativeSource);
            }
            if (!binding.ElementName().empty())
            {
                glyphBinding.ElementName(binding.ElementName());
            }
            glyphBinding.Mode(winrt::BindingMode::OneWay);
            glyphBinding.Converter(m_checkGlyphConverter.get());
            winrt::BindingOperations::SetBinding(glyph, winrt::FontIcon::GlyphProperty(), glyphBinding);
        }
        // The glyph carries no text; the column header names the cell until the cell peer reports the check state.
        winrt::AutomationProperties::SetName(cell, HeaderText(column.Header()));
        cellVisual.Child(glyph);
    }
    else if (auto const boundColumn = column.try_as<winrt::DataGridBoundColumn>())
    {
        winrt::TextBlock text;
        text.VerticalAlignment(winrt::VerticalAlignment::Center);
        text.TextTrimming(winrt::TextTrimming::CharacterEllipsis);
        if (auto const binding = boundColumn.Binding())
        {
            winrt::BindingOperations::SetBinding(text, winrt::TextBlock::TextProperty(), binding);
            BindCellAutomationName(cell, binding);
        }
        cellVisual.Child(text);
    }

    return cell;
}

void DataGrid::SyncAllRowElements()
{
    m_lastVisibleRange = VisibleScrollingRange();

    // Pooled rows are still repeater children; syncing them too keeps every reuse cheap.
    if (auto const repeater = m_rowsRepeater.get())
    {
        const int32_t count = winrt::VisualTreeHelper::GetChildrenCount(repeater);
        for (int32_t index = 0; index < count; ++index)
        {
            if (auto const row = winrt::VisualTreeHelper::GetChild(repeater, index).try_as<winrt::UIElement>())
            {
                SyncRowElement(row);
            }
        }
    }
}

void DataGrid::ApplyHorizontalOffset(double offset)
{
    m_horizontalOffset = offset;

    if (auto const scrollingHeaders = m_scrollingHeadersPanel.get())
    {
        SetTranslateX(scrollingHeaders, -offset);
        SetLeadingClip(scrollingHeaders, offset);
    }

    if (VisibleScrollingRange() != m_lastVisibleRange)
    {
        SyncAllRowElements();
        return;
    }

    if (auto const repeater = m_rowsRepeater.get())
    {
        const int32_t count = winrt::VisualTreeHelper::GetChildrenCount(repeater);
        for (int32_t index = 0; index < count; ++index)
        {
            if (auto const row = RowPanelOf(winrt::VisualTreeHelper::GetChild(repeater, index)))
            {
                ApplyHorizontalOffsetToRow(row);
            }
        }
    }
}

void DataGrid::ApplyHorizontalOffsetToRow(const winrt::Grid& row)
{
    if (row.Children().Size() != 2)
    {
        return;
    }

    SetTranslateX(row.Children().GetAt(0), m_horizontalOffset);
    SetLeadingClip(row.Children().GetAt(1), m_horizontalOffset);
}

void DataGrid::MeasureAutoWidthCells(const winrt::UIElement& rowElement)
{
    auto const row = RowPanelOf(rowElement);
    if (!row)
    {
        return;
    }

    // Auto columns grow to the widest realized cell; they never shrink while the columns are unchanged.
    bool grew = false;
    for (auto const& panelElement : row.Children())
    {
        auto const panel = panelElement.try_as<winrt::Panel>();
        if (!panel)
        {
            continue;
        }

        for (auto const& cell : panel.Children())
        {
            const int32_t columnIndex = ColumnIndexOf(cell);
            if (columnIndex < 0 || static_cast<size_t>(columnIndex) >= m_autoCellWidths.size() || columnIndex >= static_cast<int32_t>(m_columns.Size()))
            {
                continue;
            }

            auto const column = m_columns.GetAt(static_cast<uint32_t>(columnIndex));
            if (column && column.Width().GridUnitType == winrt::GridUnitType::Auto)
            {
                cell.Measure(UnboundedSize());
                const double width = cell.DesiredSize().Width;
                if (width > m_autoCellWidths[static_cast<size_t>(columnIndex)] + 0.5)
                {
                    m_autoCellWidths[static_cast<size_t>(columnIndex)] = width;
                    grew = true;
                }
            }
        }
    }

    if (grew)
    {
        InvalidateMeasure();
    }
}

winrt::Size DataGrid::MeasureOverride(winrt::Size const& availableSize)
{
    auto const border = BorderThickness();
    m_lastAvailableWidth = static_cast<double>(availableSize.Width) - border.Left - border.Right;
    if (ResolveColumnWidths(m_lastAvailableWidth))
    {
        ++m_widthsVersion;
        UpdateColumnHeaderWidths();
        SyncAllRowElements();
        UpdateFrozenEdgeDivider();
    }

    return __super::MeasureOverride(availableSize);
}

winrt::Size DataGrid::ArrangeOverride(winrt::Size const& finalSize)
{
    auto const result = __super::ArrangeOverride(finalSize);

    UpdateColumnActualWidths();

    // The viewport is only known after arrange; realize the columns it now shows.
    if (VisibleScrollingRange() != m_lastVisibleRange)
    {
        SyncAllRowElements();
    }

    return result;
}

winrt::AutomationPeer DataGrid::OnCreateAutomationPeer()
{
    return winrt::make<DataGridAutomationPeer>(*this);
}

void DataGrid::OnKeyDown(winrt::KeyRoutedEventArgs const& args)
{
    if (!args.Handled() && HandleSelectionKey(args))
    {
        args.Handled(true);
        return;
    }

    __super::OnKeyDown(args);
}

void DataGrid::OnPropertyChanged(const winrt::DependencyPropertyChangedEventArgs& args)
{
    auto const property = args.Property();
    if (property == s_ItemsSourceProperty)
    {
        OnItemsSourceChanged();
    }
    else if (property == s_AutoGenerateColumnsProperty)
    {
        RegenerateColumns();
    }
    else if (property == s_CanUserSortColumnsProperty)
    {
        RefreshColumnHeaderSortStates();
    }
    else if (property == s_FrozenColumnCountProperty)
    {
        if (FrozenColumnCount() < 0)
        {
            // Restore the previous count before rejecting, so the grid never lays out with a negative value.
            SetValue(s_FrozenColumnCountProperty, args.OldValue());
            throw winrt::hresult_invalid_argument(L"FrozenColumnCount must not be negative.");
        }

        // The frozen/scrolling split moves cells between panels, so rebuild rows and headers.
        ++m_columnsVersion;
        RebuildColumnHeaders();
        SyncAllRowElements();
        UpdateFrozenEdgeDivider();
        UpdateVisualState(true /* useTransitions */);
        InvalidateMeasure();
    }
    else if (property == s_SelectionModeProperty)
    {
        const auto mode = SelectionMode();
        if (mode != winrt::DataGridSelectionMode::Extended &&
            mode != winrt::DataGridSelectionMode::Single &&
            mode != winrt::DataGridSelectionMode::None)
        {
            SetValue(s_SelectionModeProperty, args.OldValue());
            throw winrt::hresult_invalid_argument(L"SelectionMode is not a DataGridSelectionMode value.");
        }

        m_selectionController.OnSelectionModeChanged();
    }
    else if (property == s_SelectionUnitProperty)
    {
        const auto unit = SelectionUnit();
        if (unit != winrt::DataGridSelectionUnit::FullRow && unit != winrt::DataGridSelectionUnit::Cell)
        {
            SetValue(s_SelectionUnitProperty, args.OldValue());
            throw winrt::hresult_invalid_argument(L"SelectionUnit is not a DataGridSelectionUnit value.");
        }

        m_selectionController.OnSelectionUnitChanged();
    }
    else if (property == s_SelectedItemProperty)
    {
        m_selectionController.OnSelectedItemChanged(args.NewValue());
    }
}

void DataGrid::OnLoaded(const winrt::IInspectable& /*sender*/, const winrt::RoutedEventArgs& /*args*/)
{
    if (!m_isRowsSourceAttached && m_rowsRepeater.get())
    {
        AttachRowsSource();
    }
}

void DataGrid::OnUnloaded(const winrt::IInspectable& /*sender*/, const winrt::RoutedEventArgs& /*args*/)
{
    // Unloaded can arrive after a re-parent's Loaded; only detach when the grid is really out of the tree.
    if (!IsLoaded())
    {
        DetachRowsSource();
    }
}

void DataGrid::OnItemsSourceChanged()
{
    m_rowsView.SetSource(ItemsSource());
    m_sortController.OnSourceChanged();
    if (m_isRowsSourceAttached)
    {
        AttachRowsSource();
    }

    RegenerateColumns();
    // 05-lld.md "Dependency properties": a new source clears the selection.
    m_selectionController.OnSourceChanged();
}

void DataGrid::AttachRowsSource()
{
    m_itemsSourceViewCollectionChangedRevoker.revoke();

    // Changes are observed on the source; the repeater shows the display order (source or sort permutation).
    if (auto const sourceView = m_rowsView.SourceView())
    {
        m_itemsSourceViewCollectionChangedRevoker = sourceView.CollectionChanged(winrt::auto_revoke, { this, &DataGrid::OnItemsSourceViewCollectionChanged });
    }

    if (auto const repeater = m_rowsRepeater.get())
    {
        repeater.ItemsSource(m_rowsView.View());
    }

    m_isRowsSourceAttached = true;
}

void DataGrid::DetachRowsSource()
{
    // Drops every path from the app's collection back to the grid's visuals while the grid is not live.
    m_itemsSourceViewCollectionChangedRevoker.revoke();
    if (auto const repeater = m_rowsRepeater.get())
    {
        repeater.ItemsSource(nullptr);
    }

    m_isRowsSourceAttached = false;
}

void DataGrid::OnItemsSourceViewCollectionChanged(const winrt::IInspectable& /*sender*/, const winrt::NotifyCollectionChangedEventArgs& args)
{
    if (args.Action() == winrt::NotifyCollectionChangedAction::Reset)
    {
        m_rowsView.BumpGeneration();
    }

    // A source that starts empty generates its columns from the first item that arrives.
    if (AutoGenerateColumns() && m_generatedColumns.empty())
    {
        RegenerateColumns();
    }

    // A sorted grid shows a snapshot of the source; re-sort it with the same keys.
    m_sortController.OnSourceChanged();
    m_selectionController.OnSourceCollectionChanged(args);
}

void DataGrid::RegenerateColumns()
{
    RemoveGeneratedColumns();

    if (!AutoGenerateColumns() || m_rowsView.Size() == 0)
    {
        return;
    }

    auto generated = m_columnGenerator.Generate(m_rowsView.GetAt(0));
    for (auto const& column : generated)
    {
        m_generatedColumns.push_back(column);
        m_columns.Append(column);
    }
}

void DataGrid::RemoveGeneratedColumns()
{
    auto generated = std::move(m_generatedColumns);
    m_generatedColumns.clear();
    for (auto const& column : generated)
    {
        uint32_t index{};
        if (m_columns.IndexOf(column, index))
        {
            m_columns.RemoveAt(index);
        }
    }
}

void DataGrid::OnScrollViewerViewChanging(const winrt::IInspectable& /*sender*/, const winrt::ScrollViewerViewChangingEventArgs& args)
{
    ApplyHorizontalOffset(args.NextView().HorizontalOffset());
}

void DataGrid::OnScrollViewerViewChanged(const winrt::IInspectable& /*sender*/, const winrt::ScrollViewerViewChangedEventArgs& /*args*/)
{
    if (auto const scrollViewer = m_scrollViewer.get())
    {
        ApplyHorizontalOffset(scrollViewer.HorizontalOffset());
    }
}

void DataGrid::OnRepeaterElementPrepared(const winrt::ItemsRepeater& /*sender*/, const winrt::ItemsRepeaterElementPreparedEventArgs& args)
{
    if (m_clearingRow.get() == args.Element())
    {
        m_clearingRow = nullptr;
    }

    // The repeater sets the row's DataContext before raising this, so the cells hold their bound values.
    MeasureAutoWidthCells(args.Element());
    UpdateRowSelectionVisual(args.Element());
}

winrt::IVector<winrt::DataGridColumn> DataGrid::Columns()
{
    return m_columns;
}

winrt::IVector<winrt::IInspectable> DataGrid::SelectedItems()
{
    return m_selectedItems;
}

winrt::IVector<winrt::DataGridCellInfo> DataGrid::SelectedCells()
{
    return m_selectedCells;
}

bool DataGrid::BeginEdit()
{
    return false;
}

bool DataGrid::CommitEdit()
{
    return true;
}

bool DataGrid::CancelEdit()
{
    return true;
}
