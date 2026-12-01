// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

using System;
using System.Collections.Generic;
using Common;
using Microsoft.UI.Xaml.Tests.MUXControls.InteractionTests.Common;
using Microsoft.UI.Xaml.Tests.MUXControls.InteractionTests.Infra;
using Microsoft.Windows.Apps.Test.Automation;
using Microsoft.Windows.Apps.Test.Foundation;
using Microsoft.Windows.Apps.Test.Foundation.Controls;
using Microsoft.Windows.Apps.Test.Foundation.Patterns;
using MUXTestInfra.Shared.Infra;
using WEX.TestExecution;
using WEX.TestExecution.Markup;

namespace Microsoft.UI.Xaml.Tests.MUXControls.InteractionTests
{
    [TestClass]
    public class DataGridTests
    {
        private const string PageName = "DataGrid Tests";
        private const string GridId = "DataGridFixture";

        [ClassInitialize]
        [TestProperty("RunAs", "User")]
        [TestProperty("Classification", "Integration")]
        [TestProperty("Platform", "Any")]
        [TestProperty("MUXControlsTestSuite", "SuiteB")]
        public static void ClassInitialize(TestContext testContext)
        {
            TestEnvironment.Initialize(testContext);
        }

        [TestCleanup]
        public void TestCleanup()
        {
            TestCleanupHelper.Cleanup();
        }

        [TestMethod]
        public void SourceColumnsAndVirtualization_Interaction()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                UIObject grid = RequireGrid();
                Verify.AreEqual("Orders", grid.Name);
                Verify.IsGreaterThan(grid.Children.Count, 1, "The grid must expose headers and realized rows.");

                InvokeButton("LoadLargeSourceButton");
                Verify.AreEqual("Rows: 100000", RequireElement("DataGridRowCountStatus").Name);
                Verify.IsLessThan(grid.Children.Count, 1000, "The UIA tree must stay bounded after loading 100,000 rows.");

                InvokeButton("ScrollEndButton");
                Verify.AreEqual("Scrolled: end", RequireElement("DataGridEventStatus").Name);
            }
        }

        [TestMethod]
        public void Resize_MouseKeyboardTouchPen()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                UIObject header = RequireHeader("Customer");
                header.SetFocus();
                var before = header.BoundingRectangle.Width;
                KeyboardHelper.PressKey(Key.Right, ModifierKey.Alt);
                Wait.ForIdle();
                ElementCache.Clear();
                var after = RequireHeader("Customer").BoundingRectangle.Width;
                Verify.AreEqual(before + 8, after, "Alt+Right must resize the LTR header by 8 DIP.");

                InvokeButton("ExercisePointerResizeButton");
                Verify.AreEqual("Resize: mouse=150 touch=140 pen=140", RequireElement("DataGridEventStatus").Name);
            }
        }

        [TestMethod]
        public void SortAndSelection_Interaction()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                UIObject header = RequireHeader("Customer");
                header.SetFocus();
                KeyboardHelper.PressKey(Key.Enter);
                Wait.ForIdle();
                Verify.IsTrue(RequireElement("DataGridSortStatus").Name.Contains("Customer"),
                    "Header activation must raise Sorting for Customer.");

                UIObject firstRow = RequireRowsHost().Children[0];
                firstRow.SetFocus();
                KeyboardHelper.PressKey(Key.Space);
                Wait.ForIdle();
                Verify.AreEqual("Selected: 1", RequireElement("DataGridSelectionStatus").Name);

                InvokeButton("ExerciseSelectionButton");
                Verify.AreEqual("Selection: pointer touch pen cell range", RequireElement("DataGridEventStatus").Name);
            }
        }

        [TestMethod]
        public void KeyboardNavigation_DataDriven()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                foreach (KeyboardCase testCase in KeyboardCases)
                {
                    InvokeButton("ResetFixtureButton");
                    testCase.Setup?.Invoke();
                    UIObject start = testCase.Start == "before"
                        ? RequireElement("BeforeGridButton")
                        : testCase.Start == "after"
                            ? RequireElement("AfterGridButton")
                            : testCase.Start == "header"
                                ? RequireHeader("Customer")
                                : RequireCell(0, 0);
                    start.SetFocus();
                    Wait.ForIdle();
                    Verify.IsTrue(start.HasKeyboardFocus,
                        $"Precondition: keyboard case '{testCase.Name}' must begin on its requested element.");
                    testCase.Send();
                    Wait.ForIdle();
                    ElementCache.Clear();
                    if (testCase.ExpectedStatus != null)
                    {
                        Verify.AreEqual(testCase.ExpectedStatus, RequireElement("DataGridKeyboardStatus").Name,
                            $"Keyboard case '{testCase.Name}' produced the wrong state result.");
                    }
                    testCase.VerifyResult?.Invoke();
                }
            }
        }

        [TestMethod]
        public void UiaPatternsAndEvents_Interaction()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                UIObject grid = RequireGrid();
                var gridPattern = new GridImplementation<UIObject>(grid, UIObject.Factory);
                var tablePattern = new TableImplementation<UIObject>(grid, UIObject.Factory);
                Verify.IsTrue(gridPattern.IsAvailable, "DataGrid must expose Grid.");
                Verify.IsTrue(tablePattern.IsAvailable, "DataGrid must expose Table.");
                Verify.IsNotNull(gridPattern.GetCell(2, 2), "Grid.GetItem must return the last cell.");
                Verify.AreEqual(3, tablePattern.ColumnHeaders.Count);

                UIObject customerHeader = RequireHeader("Customer");
                Verify.IsTrue(new InvokeImplementation(customerHeader).IsAvailable, "Headers must expose Invoke.");

                InvokeButton("ExerciseUiaButton");
                Verify.AreEqual("UIA: unrealized=87654 events=focus,selection,structure",
                    RequireElement("DataGridEventStatus").Name);
            }
        }

        [TestMethod]
        public void Theme_Switch_Live()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                UIObject grid = RequireGrid();
                Verify.IsGreaterThan(RequireRowsHost().Children.Count, 0,
                    "Precondition: the themed state must contain a realized row.");
                InvokeButton("SelectAndSortButton");
                var gridIdentity = grid.RuntimeId;
                UIObject selectedRow = RequireRowsHost().Children[0];
                var selection = new SelectionItemImplementation<UIObject>(selectedRow, UIObject.Factory);
                Verify.IsTrue(selection.IsAvailable && selection.IsSelected,
                    "Precondition: the state being switched must be selected through the DataGrid provider.");
                InvokeButton("ToggleThemeButton");
                Verify.AreEqual("Theme: Dark", RequireElement("DataGridThemeStatus").Name);
                ElementCache.Clear();
                Verify.AreEqual(gridIdentity, RequireGrid().RuntimeId, "A live theme switch must not replace the grid.");
                Verify.AreEqual("Selected: 1", RequireElement("DataGridSelectionStatus").Name);
                selectedRow = RequireRowsHost().Children[0];
                Verify.IsTrue(new SelectionItemImplementation<UIObject>(selectedRow, UIObject.Factory).IsSelected,
                    "A live theme switch must preserve provider selection state.");
            }
        }

        [TestMethod]
        public void HighContrast_NonColorStates()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                InvokeButton("HighContrastFixtureButton");
                Verify.AreEqual("HC: selected focus sorted checked", RequireElement("DataGridThemeStatus").Name);
                Verify.IsTrue(RequireHeader("Customer").Name.Contains("Customer"),
                    "The sorted header must retain a non-color text label.");
            }
        }

        [TestMethod]
        public void Rtl_FrozenAndNavigation()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                InvokeButton("ToggleRtlButton");
                UIObject customer = RequireHeader("Customer");
                UIObject order = RequireHeader("Order");
                Verify.IsGreaterThan(customer.BoundingRectangle.Left, order.BoundingRectangle.Left,
                    "The first logical column must be on the right in RTL.");
                customer.SetFocus();
                KeyboardHelper.PressKey(Key.Left);
                Wait.ForIdle();
                ElementCache.Clear();
                Verify.IsTrue(RequireHeader("Order").HasKeyboardFocus,
                    "Left from the first logical header in RTL must focus the next visual header.");
            }
        }

        [TestMethod]
        public void Dpi_ScaleMatrix_DipStable()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                var matrix = new[]
                {
                    new { Id = "100", Factor = 1.0 },
                    new { Id = "150", Factor = 1.5 },
                    new { Id = "200", Factor = 2.0 },
                    new { Id = "300", Factor = 3.0 },
                    new { Id = "ancestor-200", Factor = 2.0 },
                };
                foreach (var scale in matrix)
                {
                    InvokeButton("Scale" + scale.Id + "Button");
                    Verify.AreEqual("DIP width: 140", RequireElement("DataGridScaleStatus").Name,
                        $"ActualWidth changed at scale {scale.Id}.");
                    var renderedWidth = RequireHeader("Customer").BoundingRectangle.Width;
                    Verify.IsTrue(Math.Abs(renderedWidth - (140 * scale.Factor)) <= 2,
                        $"Rendered width {renderedWidth} did not scale from the stable 140 DIP width at {scale.Id}.");
                }
            }
        }

        [TestMethod]
        public void DisabledAndInputModalities_Interaction()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                UIObject rowsHost = RequireRowsHost();
                Verify.IsGreaterThan(rowsHost.Children.Count, 0,
                    "Precondition: a DataGrid row must be realized before disabled input behavior can be tested.");

                InvokeButton("ToggleEnabledButton");
                RequireGrid().SetFocus();
                KeyboardHelper.PressKey(Key.Space);
                Wait.ForIdle();
                Verify.IsFalse(RequireGrid().HasKeyboardFocus, "A disabled grid must not accept focus.");
                Verify.AreEqual("Selected: 0", RequireElement("DataGridSelectionStatus").Name);
            }
        }

        [TestMethod]
        public void Localization_Strings_FromResources()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                InvokeButton("PseudoLocalizationButton");
                string probe = RequireElement("DataGridLocalizationProbe").Name;
                Verify.IsTrue(probe.Contains("[!!") && probe.Contains("Çħëçķëď"),
                    "Sort and check-state strings must come from pseudo-localized resources.");
                Verify.IsGreaterThan(RequireHeader("Customer").BoundingRectangle.Width, 0,
                    "The localized header and sort glyph must remain visible.");
            }
        }

        [TestMethod]
        public void NegativeV1Features_Interaction()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                UIObject grid = RequireGrid();
                grid.SetFocus();
                KeyboardHelper.PressKey(Key.F2);
                KeyboardHelper.PressKey(Key.c, ModifierKey.Control);
                Wait.ForIdle();
                Verify.AreEqual("Values: unchanged; clipboard: sentinel", RequireElement("DataGridNegativeStatus").Name);
                Verify.IsFalse(ContainsClassName(grid, "Edit"), "V1 must not expose an editor.");
                Verify.IsFalse(ContainsClassName(grid, "Tree"), "V1 must not expose tree or group UI.");
            }
        }

        [TestMethod]
        public void Axe_NonDefaultStates()
        {
            using (var setup = new TestSetupHelper(PageName))
            {
                InvokeButton("SelectAndSortButton");
                InvokeButton("ToggleThemeButton");
                Verify.AreEqual("Selected: 1", RequireElement("DataGridSelectionStatus").Name,
                    "Precondition: Axe scans a selected, sorted, non-default-theme grid.");
                AxeTestHelper.TestForAxeIssues();
            }
        }

        private static readonly IReadOnlyList<KeyboardCase> KeyboardCases = new[]
        {
            new KeyboardCase("Tab entry", "before", () => KeyboardHelper.PressKey(Key.Tab), null, verifyResult: () => VerifyCellFocused(0, 0)),
            new KeyboardCase("Shift+Tab entry", "after", () => KeyboardHelper.PressKey(Key.Tab, ModifierKey.Shift), null, verifyResult: () => VerifyCellFocused(0, 0)),
            new KeyboardCase("Tab exit", "body", () => KeyboardHelper.PressKey(Key.Tab), null, verifyResult: () => Verify.IsTrue(RequireElement("AfterGridButton").HasKeyboardFocus)),
            new KeyboardCase("Shift+Tab exit", "body", () => KeyboardHelper.PressKey(Key.Tab, ModifierKey.Shift), null, verifyResult: () => Verify.IsTrue(RequireElement("BeforeGridButton").HasKeyboardFocus)),
            new KeyboardCase("Arrows", "body", () => KeyboardHelper.PressKey(Key.Down), null, verifyResult: () => VerifyCellFocused(1, 0)),
            new KeyboardCase("RTL arrows", "body", () => KeyboardHelper.PressKey(Key.Left), null,
                setup: () => InvokeButton("ToggleRtlButton"), verifyResult: () => VerifyCellFocused(0, 1)),
            new KeyboardCase("Home", "body", () => KeyboardHelper.PressKey(Key.Home), null, verifyResult: () => VerifyCellFocused(0, 0)),
            new KeyboardCase("End", "body", () => KeyboardHelper.PressKey(Key.End), null, verifyResult: () => VerifyCellFocused(0, 2)),
            new KeyboardCase("Ctrl+Home", "body", () => KeyboardHelper.PressKey(Key.Home, ModifierKey.Control), null, verifyResult: () => VerifyCellFocused(0, 0)),
            new KeyboardCase("Ctrl+End", "body", () => KeyboardHelper.PressKey(Key.End, ModifierKey.Control), null, verifyResult: () => VerifyCellFocused(2, 2)),
            new KeyboardCase("Ctrl+arrows", "body", () => KeyboardHelper.PressKey(Key.Down, ModifierKey.Control), null, verifyResult: () => VerifyCellFocused(2, 0)),
            new KeyboardCase("Page", "body", () => KeyboardHelper.PressKey(Key.PageDown), null, verifyResult: () => VerifyCellFocused(2, 0)),
            new KeyboardCase("Space", "body", () => KeyboardHelper.PressKey(Key.Space), null, verifyResult: () => VerifySelectionStatus("Selected: 1")),
            new KeyboardCase("Ctrl+Space", "body", () => KeyboardHelper.PressKey(Key.Space, ModifierKey.Control), null, verifyResult: () => VerifySelectionStatus("Selected: 1")),
            new KeyboardCase("Shift range", "body", () => KeyboardHelper.PressKey(Key.Down, ModifierKey.Shift), null, verifyResult: () => VerifySelectionStatus("Selected: 2")),
            new KeyboardCase("Ctrl+A", "body", () => KeyboardHelper.PressKey(Key.a, ModifierKey.Control), null, verifyResult: () => VerifySelectionStatus("Selected: 3")),
            new KeyboardCase("Header sort", "header", () => KeyboardHelper.PressKey(Key.Enter), "Sort: primary", verifyResult: VerifyCustomerSort),
            new KeyboardCase("Add sort", "header", () => KeyboardHelper.PressKey(Key.Enter, ModifierKey.Shift), "Sort: secondary", verifyResult: VerifyCustomerSort),
            new KeyboardCase("Header resize", "header", () => KeyboardHelper.PressKey(Key.Right, ModifierKey.Alt), null,
                setup: CaptureCustomerHeaderWidth, verifyResult: VerifyCustomerHeaderResized),
            new KeyboardCase("Header down", "header", () => KeyboardHelper.PressKey(Key.Down), null, verifyResult: () => VerifyCellFocused(0, 0)),
            new KeyboardCase("Enter bubble", "body", () => KeyboardHelper.PressKey(Key.Enter), "Unhandled: Enter"),
            new KeyboardCase("Escape bubble", "body", () => KeyboardHelper.PressKey(Key.Escape), "Unhandled: Escape"),
            new KeyboardCase("F2 no edit", "body", () => KeyboardHelper.PressKey(Key.F2), "Edit: none"),
        };

        private static double _customerHeaderWidth;

        private static UIObject RequireGrid()
        {
            return RequireElement(GridId);
        }

        private static UIObject RequireRowsHost()
        {
            UIObject grid = RequireGrid();
            Verify.IsGreaterThan(grid.Children.Count, 1, "DataGrid must expose a rows host.");
            return grid.Children[grid.Children.Count - 1];
        }

        private static UIObject RequireCell(int row, int column)
        {
            var gridPattern = new GridImplementation<UIObject>(RequireGrid(), UIObject.Factory);
            UIObject cell = gridPattern.GetCell(row, column);
            Verify.IsNotNull(cell, $"Cell ({row},{column}) was not exposed through Grid.");
            return cell;
        }

        private static void VerifyCellFocused(int row, int column)
        {
            Verify.IsTrue(RequireCell(row, column).HasKeyboardFocus,
                $"Cell ({row},{column}) must have UIA keyboard focus.");
        }

        private static void VerifyCustomerHeaderFocused()
        {
            Verify.IsTrue(RequireHeader("Customer").HasKeyboardFocus,
                "Keyboard header commands must leave focus on the Customer header.");
        }

        private static void VerifyCustomerSort()
        {
            VerifyCustomerHeaderFocused();
            Verify.IsTrue(RequireElement("DataGridSortStatus").Name.Contains("Customer"),
                "Keyboard sorting must raise the DataGrid Sorting event for Customer.");
        }

        private static void VerifySelectionStatus(string expected)
        {
            Verify.AreEqual(expected, RequireElement("DataGridSelectionStatus").Name);
        }

        private static void CaptureCustomerHeaderWidth()
        {
            _customerHeaderWidth = RequireHeader("Customer").BoundingRectangle.Width;
        }

        private static void VerifyCustomerHeaderResized()
        {
            VerifyCustomerHeaderFocused();
            Verify.AreEqual(_customerHeaderWidth + 8, RequireHeader("Customer").BoundingRectangle.Width,
                "Alt+Right must resize the LTR header by 8 DIP.");
        }

        private static UIObject RequireHeader(string name)
        {
            UIObject grid = RequireGrid();
            Verify.IsGreaterThan(grid.Children.Count, 0, "DataGrid must expose a header host.");
            foreach (UIObject header in grid.Children[0].Children)
            {
                if (header.Name == name || (header.Name != null && header.Name.StartsWith(name, StringComparison.Ordinal)))
                {
                    return header;
                }
            }
            Verify.Fail($"Header '{name}' was not found.");
            return null;
        }

        private static UIObject RequireElement(string id)
        {
            UIObject element = FindElement.ById(id);
            Verify.IsNotNull(element, $"Element '{id}' was not found.");
            return element;
        }

        private static void InvokeButton(string id)
        {
            var button = new Button(RequireElement(id));
            button.Invoke();
            Wait.ForIdle();
            ElementCache.Clear();
        }

        private static bool ContainsClassName(UIObject root, string fragment)
        {
            if (root.ClassName != null && root.ClassName.IndexOf(fragment, StringComparison.OrdinalIgnoreCase) >= 0)
            {
                return true;
            }
            foreach (UIObject child in root.Children)
            {
                if (ContainsClassName(child, fragment))
                {
                    return true;
                }
            }
            return false;
        }

        private sealed class KeyboardCase
        {
            public KeyboardCase(
                string name,
                string start,
                Action send,
                string expectedStatus,
                Action setup = null,
                Action verifyResult = null)
            {
                Name = name;
                Start = start;
                Send = send;
                ExpectedStatus = expectedStatus;
                Setup = setup;
                VerifyResult = verifyResult;
            }

            public string Name { get; }
            public string Start { get; }
            public Action Send { get; }
            public string ExpectedStatus { get; }
            public Action Setup { get; }
            public Action VerifyResult { get; }
        }
    }
}
