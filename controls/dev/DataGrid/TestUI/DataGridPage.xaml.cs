using System;
using System.Collections.ObjectModel;
using System.Reflection;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Automation;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Data;

namespace MUXControlsTestApp
{
    public sealed partial class DataGridPage : Page
    {
        private readonly ObservableCollection<OrderRow> rows = new ObservableCollection<OrderRow>();
        private object fixtureGrid;
        private int eventCount;

        public DataGridPage()
        {
            InitializeComponent();
            rows.Add(new OrderRow("Contoso", "1001", true));
            rows.Add(new OrderRow("Fabrikam", "1002", false));
            rows.Add(new OrderRow("Adventure Works", "1003", null));
            fixtureGrid = CreateFixture();
            if (fixtureGrid != null)
            {
                FixtureHost.Content = fixtureGrid;
            }
            else
            {
                EventStatus.Text = "DataGrid implementation unavailable";
            }
        }

        private void FixtureGrid_SelectionChanged(object sender, object args)
        {
            eventCount++;
            var selectedItems = sender.GetType().GetProperty("SelectedItems").GetValue(sender);
            var countProperty = selectedItems.GetType().GetProperty("Count")
                ?? selectedItems.GetType().GetProperty("Size");
            var count = countProperty.GetValue(selectedItems);
            SelectionStatus.Text = $"Selected: {count}";
            EventStatus.Text = $"SelectionChanged: {eventCount}";
        }

        private void FixtureGrid_Sorting(object sender, object args)
        {
            eventCount++;
            var column = args.GetType().GetProperty("Column").GetValue(args);
            var header = column.GetType().GetProperty("Header").GetValue(column);
            var direction = args.GetType().GetProperty("Direction").GetValue(args);
            SortStatus.Text = $"Sort: {header}, {direction}";
            EventStatus.Text = $"Sorting: {eventCount}";
        }

        private void ToggleThemeButton_Click(object sender, RoutedEventArgs e)
        {
            RequestedTheme = RequestedTheme == ElementTheme.Dark ? ElementTheme.Light : ElementTheme.Dark;
            ThemeStatus.Text = $"Theme: {RequestedTheme}";
        }

        private void ToggleEnabledButton_Click(object sender, RoutedEventArgs e)
        {
            if (fixtureGrid != null)
            {
                var enabled = !(bool)Get(fixtureGrid, "IsEnabled");
                Set(fixtureGrid, "IsEnabled", enabled);
                EventStatus.Text = $"Enabled: {enabled}";
            }
        }

        private object CreateFixture()
        {
            var gridType = FindType("Microsoft.UI.Xaml.Controls.Tabular.DataGrid");
            if (gridType == null)
            {
                return null;
            }

            var grid = Activator.CreateInstance(gridType);
            AutomationProperties.SetAutomationId((DependencyObject)grid, "DataGridFixture");
            AutomationProperties.SetName((DependencyObject)grid, "Orders");
            Set(grid, "ItemsSource", rows);
            Set(grid, "CanUserResizeColumns", true);
            Set(grid, "CanUserSortColumns", true);
            Set(grid, "FrozenColumnCount", 1);
            SetEnum(grid, "SelectionMode", "Extended");
            SetEnum(grid, "SelectionUnit", "FullRow");
            AddColumn(grid, "Microsoft.UI.Xaml.Controls.Tabular.DataGridTextColumn", "Customer", "Customer", 140.0);
            AddColumn(grid, "Microsoft.UI.Xaml.Controls.Tabular.DataGridTextColumn", "Order", "OrderNumber", 100.0);
            AddColumn(grid, "Microsoft.UI.Xaml.Controls.Tabular.DataGridCheckBoxColumn", "Shipped", "Shipped", 100.0);
            AttachEvent(grid, "SelectionChanged", nameof(FixtureGrid_SelectionChanged));
            AttachEvent(grid, "Sorting", nameof(FixtureGrid_Sorting));
            return grid;
        }

        private void AddColumn(object grid, string typeName, string header, string path, double width)
        {
            var column = Activator.CreateInstance(FindType(typeName));
            Set(column, "Header", header);
            Set(column, "Binding", new Binding { Path = new PropertyPath(path) });
            Set(column, "Width", new GridLength(width));
            var columns = Get(grid, "Columns");
            columns.GetType().GetMethod("Add").Invoke(columns, new[] { column });
        }

        private void AttachEvent(object source, string eventName, string methodName)
        {
            var eventInfo = source.GetType().GetEvent(eventName);
            var handler = Delegate.CreateDelegate(
                eventInfo.EventHandlerType,
                this,
                GetType().GetMethod(methodName, BindingFlags.Instance | BindingFlags.NonPublic),
                false);
            if (handler != null)
            {
                eventInfo.AddEventHandler(source, handler);
            }
        }

        private static Type FindType(string typeName)
        {
            var type = Type.GetType(typeName, false);
            if (type != null)
            {
                return type;
            }

            foreach (var assembly in AppDomain.CurrentDomain.GetAssemblies())
            {
                type = assembly.GetType(typeName);
                if (type != null)
                {
                    return type;
                }
            }

            return null;
        }

        private static object Get(object instance, string propertyName)
        {
            return instance.GetType().GetProperty(propertyName).GetValue(instance);
        }

        private static void Set(object instance, string propertyName, object value)
        {
            instance.GetType().GetProperty(propertyName).SetValue(instance, value);
        }

        private static void SetEnum(object instance, string propertyName, string value)
        {
            var property = instance.GetType().GetProperty(propertyName);
            property.SetValue(instance, Enum.Parse(property.PropertyType, value));
        }

        private sealed class OrderRow
        {
            public OrderRow(string customer, string orderNumber, bool? shipped)
            {
                Customer = customer;
                OrderNumber = orderNumber;
                Shipped = shipped;
            }

            public string Customer { get; }

            public string OrderNumber { get; }

            public bool? Shipped { get; }
        }
    }
}
