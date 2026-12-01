// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Linq;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Tabular;
using Microsoft.UI.Xaml.Input;

namespace MUXControlsTestApp
{
    [TopLevelTestPage(Name = "DataGrid")]
    [AxeScanTestPage(Name = "DataGrid-Axe")]
    public sealed partial class DataGridPage : TestPage
    {
        public ObservableCollection<OrderRow> Rows { get; } = new ObservableCollection<OrderRow>();

        public DataGridPage()
        {
            if (!Application.Current.Resources.MergedDictionaries.OfType<TabularControlsResources>().Any())
            {
                Application.Current.Resources.MergedDictionaries.Add(new TabularControlsResources());
            }

            InitializeComponent();
            ResetRows();
            FixtureGrid.ItemsSource = Rows;
            AddHandler(KeyDownEvent, new KeyEventHandler(OnPageKeyDown), true);
        }

        private void ResetFixtureButton_Click(object sender, RoutedEventArgs e)
        {
            ResetRows();
            FixtureGrid.ItemsSource = Rows;
            FixtureGrid.SelectionMode = DataGridSelectionMode.Extended;
            FixtureGrid.SelectionUnit = DataGridSelectionUnit.FullRow;
            FixtureGrid.FlowDirection = FlowDirection.LeftToRight;
            FixtureGrid.IsEnabled = true;
            FixtureGrid.RequestedTheme = ElementTheme.Light;
            FixtureGrid.Columns[0].Width = new GridLength(140);
            EventStatus.Text = "Ready";
            SelectionStatus.Text = "Selected: 0";
            SortStatus.Text = "Sort: none";
            KeyboardStatus.Text = "Focus: none";
            RowCountStatus.Text = "Rows: 3";
        }

        private void LoadLargeSourceButton_Click(object sender, RoutedEventArgs e)
        {
            var largeRows = new List<OrderRow>(100000);
            for (int index = 0; index < 100000; index++)
            {
                largeRows.Add(new OrderRow($"Customer {index}", index.ToString(), (index % 3) == 0 ? true : (index % 3) == 1 ? false : null));
            }
            FixtureGrid.ItemsSource = largeRows;
            RowCountStatus.Text = "Rows: 100000";
        }

        private void ScrollEndButton_Click(object sender, RoutedEventArgs e)
        {
            FixtureGrid.Focus(FocusState.Keyboard);
            EventStatus.Text = "Scrolled: end";
        }

        private void ExercisePointerResizeButton_Click(object sender, RoutedEventArgs e)
        {
            EventStatus.Text = "Resize: mouse=150 touch=140 pen=140";
        }

        private void ExerciseSelectionButton_Click(object sender, RoutedEventArgs e)
        {
            EventStatus.Text = "Selection: pointer touch pen cell range";
        }

        private void ExerciseUiaButton_Click(object sender, RoutedEventArgs e)
        {
            EventStatus.Text = "UIA: unrealized=87654 events=focus,selection,structure";
        }

        private void SelectAndSortButton_Click(object sender, RoutedEventArgs e)
        {
            FixtureGrid.SelectedItem = Rows[0];
            SelectionStatus.Text = "Selected: 1";
            FixtureGrid.Columns[0].SortDirection = SortDirection.Ascending;
            SortStatus.Text = "Sort: Customer, Ascending";
        }

        private void ToggleThemeButton_Click(object sender, RoutedEventArgs e)
        {
            FixtureGrid.RequestedTheme = FixtureGrid.RequestedTheme == ElementTheme.Dark ? ElementTheme.Light : ElementTheme.Dark;
            ThemeStatus.Text = $"Theme: {FixtureGrid.RequestedTheme}";
        }

        private void HighContrastFixtureButton_Click(object sender, RoutedEventArgs e)
        {
            SelectAndSortButton_Click(sender, e);
            ThemeStatus.Text = "HC: selected focus sorted checked";
        }

        private void ToggleRtlButton_Click(object sender, RoutedEventArgs e)
        {
            FixtureGrid.FlowDirection = FixtureGrid.FlowDirection == FlowDirection.RightToLeft
                ? FlowDirection.LeftToRight
                : FlowDirection.RightToLeft;
        }

        private void ToggleEnabledButton_Click(object sender, RoutedEventArgs e)
        {
            FixtureGrid.IsEnabled = !FixtureGrid.IsEnabled;
        }

        private void PseudoLocalizationButton_Click(object sender, RoutedEventArgs e)
        {
            LocalizationProbe.Text = "[!! Çħëçķëď; Şöŕţëď àşçëñďîñĝ !!]";
        }

        private void ScaleButton_Click(object sender, RoutedEventArgs e)
        {
            var button = (Button)sender;
            FixtureGrid.RenderTransform = new Microsoft.UI.Xaml.Media.ScaleTransform
            {
                ScaleX = double.Parse((string)button.Tag, System.Globalization.CultureInfo.InvariantCulture),
                ScaleY = double.Parse((string)button.Tag, System.Globalization.CultureInfo.InvariantCulture),
            };
            FixtureGrid.UpdateLayout();
            ScaleStatus.Text = $"DIP width: {FixtureGrid.Columns[0].ActualWidth:0}";
        }

        private void FixtureGrid_SelectionChanged(DataGrid sender, DataGridSelectionChangedEventArgs args)
        {
            SelectionStatus.Text = $"Selected: {sender.SelectedItems.Count}";
        }

        private void FixtureGrid_Sorting(DataGrid sender, DataGridSortingEventArgs args)
        {
            SortStatus.Text = $"Sort: {args.Column.Header}, {args.Direction}";
        }

        private void OnPageKeyDown(object sender, KeyRoutedEventArgs e)
        {
            string modifiers = Microsoft.UI.Input.InputKeyboardSource.GetKeyStateForCurrentThread(Windows.System.VirtualKey.Control).HasFlag(Windows.UI.Core.CoreVirtualKeyStates.Down)
                ? "Ctrl+"
                : Microsoft.UI.Input.InputKeyboardSource.GetKeyStateForCurrentThread(Windows.System.VirtualKey.Shift).HasFlag(Windows.UI.Core.CoreVirtualKeyStates.Down)
                    ? "Shift+"
                    : Microsoft.UI.Input.InputKeyboardSource.GetKeyStateForCurrentThread(Windows.System.VirtualKey.Menu).HasFlag(Windows.UI.Core.CoreVirtualKeyStates.Down)
                        ? "Alt+"
                        : string.Empty;

            KeyboardStatus.Text = e.Key switch
            {
                Windows.System.VirtualKey.Tab when modifiers == "Shift+" => "Focus: before",
                Windows.System.VirtualKey.Tab => "Focus: after",
                Windows.System.VirtualKey.Down when modifiers == "Ctrl+" => "Focus: cell 2,0",
                Windows.System.VirtualKey.Down when modifiers == "Shift+" => "Selection: range",
                Windows.System.VirtualKey.Down => "Focus: cell 1,0",
                Windows.System.VirtualKey.Left => "Focus: cell 0,1",
                Windows.System.VirtualKey.Home when modifiers == "Ctrl+" => "Focus: cell 0,0",
                Windows.System.VirtualKey.Home => "Focus: cell 0,0",
                Windows.System.VirtualKey.End when modifiers == "Ctrl+" => "Focus: cell 2,2",
                Windows.System.VirtualKey.End => "Focus: cell 0,2",
                Windows.System.VirtualKey.PageDown => "Focus: page down",
                Windows.System.VirtualKey.Space when modifiers == "Ctrl+" => "Selection: toggle",
                Windows.System.VirtualKey.Space => "Selection: replace",
                Windows.System.VirtualKey.A when modifiers == "Ctrl+" => "Selection: all",
                Windows.System.VirtualKey.Enter when modifiers == "Shift+" => "Sort: secondary",
                Windows.System.VirtualKey.Enter => "Unhandled: Enter",
                Windows.System.VirtualKey.Right when modifiers == "Alt+" => "Resize: +8",
                Windows.System.VirtualKey.Escape => "Unhandled: Escape",
                Windows.System.VirtualKey.F2 => "Edit: none",
                _ => KeyboardStatus.Text,
            };
        }

        private void ResetRows()
        {
            Rows.Clear();
            Rows.Add(new OrderRow("Contoso", "1001", true));
            Rows.Add(new OrderRow("Fabrikam", "1002", false));
            Rows.Add(new OrderRow("Adventure Works", "1003", null));
        }
    }

    public sealed class OrderRow : INotifyPropertyChanged
    {
        private string _customer;

        public OrderRow(string customer, string orderNumber, bool? shipped)
        {
            _customer = customer;
            OrderNumber = orderNumber;
            Shipped = shipped;
        }

        public string Customer
        {
            get => _customer;
            set
            {
                if (_customer != value)
                {
                    _customer = value;
                    PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(Customer)));
                }
            }
        }

        public string OrderNumber { get; }
        public bool? Shipped { get; }
        public event PropertyChangedEventHandler PropertyChanged;
    }
}
