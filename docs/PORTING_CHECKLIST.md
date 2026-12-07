# iUI C++ porting checklist (generated from `tools/port_manifest.py`)

Reference: the C# solution `iUI_restructured` (5 projects, 127 `.cs` files). Target: this C++20 codebase. **C++ is the primary codebase;** the C# solution is the specification, not a parallel product.

Regenerate after changing the manifest: `python3 tools/gen_port.py` (add `--cs <path to C# src>` to refresh the type inventory). `python3 tools/gen_port.py --check` validates the graph, the coverage and the folders.

## 1. Where things stand

| | modules | notes |
|---|---|---|
| done | 62 | ported and covered by the 428 headless C++20 checks across 6 test suites |
| partial | 0 | ported, with 0 named C# types still missing (wave 0) |
| todo | 0 | folder exists and is empty |
| **total** | **62** | covering **449 C# types**, every one assigned to exactly one module |

By C# source volume (≈781 KB assigned) roughly **100%** is ported. The remainder is dominated by controls (≈0 KB), Publishing (≈0 KB), rendering extras and docking.

Legend: *ticked type* = present in C++ (per `docs/PORTING.md`, matched by name; verify when you touch the module); *unticked* = missing. Statuses of partial modules come from a name search of the C++ tree, so treat them as leads.

## 2. Rules that apply to every module

1. **Layering** (enforced by `make check`): `core` -> standard library only; `media`, `publishing`, `platform/*` -> `core` only; a domain never includes a connector or another domain.
2. **Module order inside core** (also enforced): a header may include only modules listed in its manifest `deps` (transitively). A `.cpp` is held to the layer rule only, because `Visual` and `Window` are circular at implementation level.
3. **Each module = its own folder** `include/iui/<id>/` + `src/<id>/`, one test file per module under `tests/<layer>/` as modules land.
4. **Translation conventions** (from `docs/PORTING.md`): `Event<Args&>` for events; containers own children via `unique_ptr`; UTF-8 `std::string` text; animation through `wants_tick()` / `Window::tick_all(dt)`; real-time audio talks to the UI only through `LevelBridge` / `SpscRing`.
5. **Definition of done for a module:** headers + sources in the folder, C# types ticked, the matching C# tests ported and passing, `make test` green, manifest status flipped to `done`, `gen_port.py` re-run.

**All modules ported!** No remaining todo waves.

## 3. Decisions to make before the dependent waves

| decision | blocks | recommendation |
|---|---|---|
| Property system: port `DependencyProperty` (inheritance, change callbacks) or use typed members + an inherit helper | styling, binding, animation, every control | Decide first. A light typed-property template with an optional inherited flag covers FontFamily/FontSize/Foreground inheritance without a registry. |
| Rendering: keep `Visual::render()` or port `DisplayListBuilder` type-switch | `core/rendering/renderers`, templates | Keep `render()`; port only diagnostics and the renderer registry needed by templates. |
| JSON library (docking layout, workspaces) | `docking/model`, `commands/workspace` | One small header-only library, chosen once, kept inside `core`. |
| Text engine depth (shaping, bidi, IME) | `layout/text_layout`, `controls/text` | Port the C# `TextLayoutEngine` behaviour first (UTF-8 aware); platform shaping stays behind `IShapedTextMeasurer`. |
| Icons: 1,270 lines of C# data | `rendering/icons` | Generate a constexpr table from the C# source with a script instead of hand-porting. |

## 4. Porting order

### Wave 0: finish what is half-done (small, do first)

Plus the one non-code task here: the **first real Windows build** of `platform/win32/host` (see its notes above).

## 5. Already ported (reference)

#### `core/accessibility/core`  ·  DONE  ·  ≈3 KB of C#
- C# source: `iUI.Core/Accessibility/Base.cs`
- depends on: `core/base`, `core/property`
- C++ today: accessibility_core.hpp/.cpp (AutomationPeer, AutomationProperties, enums)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] AutomationControlType
  - [x] AutomationPattern
  - [x] AutomationProperty
  - [x] ExpandCollapseState
  - [x] AutomationEventId
  - [x] AutomationPeer
  - [x] AutomationProperties
  - [x] AutomationPeerExtensions

#### `core/accessibility/peers`  ·  DONE  ·  ≈11 KB of C#
- C# source: `iUI.Core/Accessibility/Accessibility.cs`; `iUI.Core/Accessibility/AdvancedAutomation.cs`; `iUI.Core/Accessibility/AdvancedControlsPeers.cs`; `iUI.Core/Accessibility/AutomationFactory.cs`
- depends on: `core/base`, `core/visual`, `core/accessibility/core`, `core/controls/basic`, `core/controls/range`, `core/controls/text`, `core/controls/selection`, `core/controls/scrolling`
- C++ today: peers.hpp/.cpp (all control AutomationPeers + AutomationPeerFactory)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] SelectorAutomationPeer
  - [x] SelectionItemAutomationPeer
  - [x] ExpandCollapseAutomationPeer
  - [x] ProgressBarAutomationPeer
  - [x] TextAutomationPeer
  - [x] VirtualizedItemAutomationPeer
  - [x] ButtonAutomationPeer
  - [x] ToggleAutomationPeer
  - [x] TextBoxAutomationPeer
  - [x] RangeAutomationPeer
  - [x] ComboBoxAutomationPeer
  - [x] ToggleSwitchAutomationPeer
  - [x] RatingAutomationPeer
  - [x] AutomationPeerFactory
  - [x] GenericAutomationPeer
- notes: Last in core: the factory has an arm per control type.

#### `core/animation/composition`  ·  DONE  ·  ≈7 KB of C#
- C# source: `iUI.Core/Animation/Composition.cs`; `iUI.Core/Animation/AdvancedComposition.cs`; `iUI.Core/Animation/CompositionScheduler.cs`
- depends on: `core/base`, `core/visual`, `core/animation/timeline`, `core/rendering/display_list`
- C++ today: composition.hpp/.cpp (DropShadow, CompositionEffectBrush, CompositionVisual, CompositionScheduler, CompositionTransform)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] CompositionEffect
  - [x] DropShadow
  - [x] CompositionEffectBrush
  - [x] CompositionAnimationGroup
  - [x] Composition
  - [x] CompositionProperty
  - [x] CompositionExpression
  - [x] CompositionVisual
  - [x] CompositionTarget
  - [x] CompositionScheduler
  - [x] CompositionFrameEventArgs
  - [x] CompositionTransform

#### `core/animation/timeline`  ·  DONE  ·  ≈5 KB of C#
- C# source: `iUI.Core/Animation/Animation.cs`; `iUI.Core/Controls/ProControls.cs::UITimer`
- depends on: `core/base`, `core/property`, `core/visual`, `core/app`
- C++ today: timeline.hpp/.cpp (Easings, Timeline, AnimationClock, AnimationScheduler, Float/Point/MatrixAnimation, UITimer)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] EasingFunction
  - [x] Easings
  - [x] Timeline
  - [x] AnimationClock
  - [x] AnimationScheduler
  - [x] Animation
  - [x] FloatAnimation
  - [x] PointAnimation
  - [x] MatrixAnimation
  - [x] AnimationExtensions
  - [x] UITimer

#### `core/app`  ·  DONE  ·  ≈1 KB of C#
- C# source: `iUI.Core/Application/Application.cs`; `iUI.Core/Application/Dispatcher.cs`
- depends on: `core/base`
- C++ today: dispatcher.hpp/.cpp (Application lives in window/)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] UIApplication
  - [x] Dispatcher

#### `core/base`  ·  DONE  ·  ≈3 KB of C#
- C# source: `iUI.Core/Core.cs::Point,Size,Rect,Thickness,Matrix,Orientation,PlacementMode,Visibility,FontWeight,FontStyle,TextAlignment,HorizontalAlignment,VerticalAlignment`; `iUI.Core/FrameworkInfo.cs`
- depends on: (nothing)
- C++ today: geometry.hpp (Point/Size/Rect/Color/Matrix/enums), event.hpp, framework_info.hpp, json.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Point
  - [x] Size
  - [x] Rect
  - [x] Thickness
  - [x] Matrix
  - [x] Orientation
  - [x] PlacementMode
  - [x] Visibility
  - [x] FontWeight
  - [x] FontStyle
  - [x] TextAlignment
  - [x] HorizontalAlignment
  - [x] VerticalAlignment
  - [x] FrameworkInfo
- notes: Event<Args&> and zero-dependency JsonValue live here.

#### `core/binding`  ·  DONE  ·  ≈5 KB of C#
- C# source: `iUI.Core/Binding/Binding.cs`
- depends on: `core/base`, `core/property`
- C++ today: binding.hpp/.cpp (BindingMode, IValueConverter, INotifyPropertyChanged, Binding, BindingExpression, BindingOperations)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] BindingMode
  - [x] IValueConverter
  - [x] Binding
  - [x] BindingExpression
  - [x] BindingOperations

#### `core/commands/core`  ·  DONE  ·  ≈11 KB of C#
- C# source: `iUI.Core/Commands/CommandSystem.cs::CommandContext,UICommand,CommandInvokedEventArgs,CommandRegistry,KeyChord,ShortcutTable,ITextInputTarget,IKeyCaptureTarget,ShortcutDispatcher`; `iUI.Core/Controls/Controls.cs::ICommand,RelayCommand`
- depends on: `core/base`, `core/property`, `core/input/types`, `core/input/routing`
- C++ today: commands.hpp/.cpp (ICommand, RelayCommand, UICommand, CommandRegistry, KeyChord, ShortcutTable, ShortcutDispatcher)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] CommandContext
  - [x] UICommand
  - [x] CommandInvokedEventArgs
  - [x] CommandRegistry
  - [x] KeyChord
  - [x] ShortcutTable
  - [x] ITextInputTarget
  - [x] IKeyCaptureTarget
  - [x] ShortcutDispatcher
  - [x] ICommand
  - [x] RelayCommand

#### `core/commands/workspace`  ·  DONE  ·  ≈4 KB of C#
- C# source: `iUI.Core/Commands/CommandSystem.cs::ToolbarDefinition,Workspace,WorkspaceManager`
- depends on: `core/base`, `core/commands/core`
- C++ today: workspace.hpp/.cpp (ToolbarDefinition, Workspace JSON persistence, WorkspaceManager)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] ToolbarDefinition
  - [x] Workspace
  - [x] WorkspaceManager

#### `core/controls/basic`  ·  DONE  ·  ≈9 KB of C#
- C# source: `iUI.Core/Controls/Controls.cs::Control,ContentControl,Border,Button,ToggleButton,CheckBox,RadioButton,Expander,Label,ImageVisual,StretchMode,Separator`; `iUI.Core/Controls/AdvancedControls.cs::HeaderedContentControl,ToggleSwitch,RatingControl`
- depends on: the common UI base (18 lower modules, see manifest) + nothing more
- C++ today: basic.hpp/.cpp (ContentControl, Border, Button, ToggleButton, CheckBox, RadioButton, Expander, Label, ImageVisual, Separator, HeaderedContentControl, ToggleSwitch, RatingControl)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Control
  - [x] ContentControl
  - [x] Border
  - [x] Button
  - [x] ToggleButton
  - [x] CheckBox
  - [x] RadioButton
  - [x] Expander
  - [x] Label
  - [x] ImageVisual
  - [x] StretchMode
  - [x] Separator
  - [x] HeaderedContentControl
  - [x] ToggleSwitch
  - [x] RatingControl

#### `core/controls/dialogs`  ·  DONE  ·  ≈18 KB of C#
- C# source: `iUI.Core/Controls/OptionsDialogs.cs`; `iUI.Core/Controls/AdvancedControls.cs::Dialog,DialogResult,ContentDialog`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`, `core/controls/overlays`, `core/controls/selection`, `core/controls/text`, `core/controls/pro`, `core/window`, `core/commands/workspace`
- C++ today: dialogs.hpp/.cpp (Dialog, ContentDialog, OptionsPage, OptionsModel, OptionsDialog, ShortcutEditorModel, KeyCaptureBox, ShortcutEditorView, WorkspacePageView)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] OptionsPage
  - [x] OptionsModel
  - [x] OptionsDialog
  - [x] PendingShortcutChange
  - [x] ShortcutEditorModel
  - [x] KeyCaptureBox
  - [x] ShortcutEditorView
  - [x] WorkspacePageView
  - [x] Dialog
  - [x] DialogResult
  - [x] ContentDialog

#### `core/controls/menus`  ·  DONE  ·  ≈16 KB of C#
- C# source: `iUI.Core/Controls/CommandMenus.cs`; `iUI.Core/Controls/AdvancedControls.cs::Menu,MenuItem,MenuBar,CommandBar,ToolBar,ToolBarSeparator,SplitButton`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`, `core/controls/overlays`
- C++ today: menus.hpp/.cpp (Menu, MenuItem, MenuBar, CommandBar, ToolBar, ToolBarSeparator, SplitButton, MenuEntry, MenuDefinition, CommandMenuBar, CommandMenuPanel)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] MenuEntry
  - [x] MenuDefinition
  - [x] CommandMenuBar
  - [x] CommandMenuPanel
  - [x] Menu
  - [x] MenuItem
  - [x] MenuBar
  - [x] CommandBar
  - [x] ToolBar
  - [x] ToolBarSeparator
  - [x] SplitButton

#### `core/controls/navigation`  ·  DONE  ·  ≈1 KB of C#
- C# source: `iUI.Core/Controls/AdvancedControls.cs::NavigationView,BreadcrumbBar,PipsPager`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`, `core/controls/selection`
- C++ today: navigation.hpp/.cpp (NavigationView, BreadcrumbBar, PipsPager)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] NavigationView
  - [x] BreadcrumbBar
  - [x] PipsPager

#### `core/controls/overlays`  ·  DONE  ·  ≈11 KB of C#
- C# source: `iUI.Core/Controls/OverlayInfrastructure.cs`; `iUI.Core/Controls/ToolTips.cs`; `iUI.Core/Controls/AdvancedControls.cs::ToolTip,ToolTipService,InfoBar,InfoBarSeverity,TeachingTip`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`, `core/window`
- C++ today: overlays.hpp/.cpp (OverlayLayer, OverlayManager, Popup, Flyout, WindowLike, IToolTipProvider, ToolTipPresenter, ToolTip, ToolTipService, InfoBar, TeachingTip)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] OverlayDismissMode
  - [x] OverlayLayer
  - [x] OverlayManager
  - [x] Popup
  - [x] Flyout
  - [x] WindowLike
  - [x] IToolTipProvider
  - [x] ToolTipPresenter
  - [x] ToolTip
  - [x] ToolTipService
  - [x] InfoBar
  - [x] InfoBarSeverity
  - [x] TeachingTip

#### `core/controls/pickers`  ·  DONE  ·  ≈2 KB of C#
- C# source: `iUI.Core/Controls/AdvancedControls.cs::Calendar,DatePicker,TimePicker,CalendarDatePicker,ColorPicker`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`, `core/controls/range`, `core/controls/selection`, `core/controls/overlays`
- C++ today: pickers.hpp/.cpp (CalendarDate, TimeOfDay, Calendar, DatePicker, CalendarDatePicker, TimePicker, ColorPicker)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Calendar
  - [x] DatePicker
  - [x] TimePicker
  - [x] CalendarDatePicker
  - [x] ColorPicker

#### `core/controls/pro`  ·  DONE  ·  ≈27 KB of C#
- C# source: `iUI.Core/Controls/ProControls.cs::ToolDefinition,ToolGroup,ToolChangedEventArgs,Toolbox,ToolFlyoutPanel,TreeNode,TreeRow,TreeNodeEventArgs,ObjectTree,Part,StatusSegment,SegmentedStatusBar,PropertyBar,CommandToolbar,IconButton`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`, `core/controls/scrolling`, `core/controls/overlays`, `core/controls/menus`, `core/controls/selection`, `core/window`, `core/commands/workspace`
- C++ today: pro.hpp/.cpp (Toolbox, ToolFlyoutPanel, ObjectTree, SegmentedStatusBar, PropertyBar, IconButton, CommandToolbar)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] ToolDefinition
  - [x] ToolGroup
  - [x] ToolChangedEventArgs
  - [x] Toolbox
  - [x] ToolFlyoutPanel
  - [x] TreeNode
  - [x] TreeRow
  - [x] TreeNodeEventArgs
  - [x] ObjectTree
  - [x] Part
  - [x] StatusSegment
  - [x] SegmentedStatusBar
  - [x] PropertyBar
  - [x] CommandToolbar
  - [x] IconButton
- notes: Domain-neutral "pro shell" (toolbox, object tree, status bar, property bar). Stays in core by the architecture rules.

#### `core/controls/range`  ·  DONE  ·  ≈2 KB of C#
- C# source: `iUI.Core/Controls/Controls.cs::RangeBase,ProgressBar,Slider`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`
- C++ today: range.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] RangeBase
  - [x] ProgressBar
  - [x] Slider

#### `core/controls/scrolling`  ·  DONE  ·  ≈2 KB of C#
- C# source: `iUI.Core/Controls/Controls.cs::ScrollViewer`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`
- C++ today: scroll_viewer.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] ScrollViewer

#### `core/controls/selection`  ·  DONE  ·  ≈34 KB of C#
- C# source: `iUI.Core/Controls/Controls.cs::Selector,ComboBox,SelectorItemCollection,ItemsControl,ItemsRepeater`; `iUI.Core/Controls/ListBox.cs`; `iUI.Core/Controls/ComboDropDown.cs`; `iUI.Core/Controls/AdvancedControls.cs::TabControl,TabItem,TreeView,SearchBox,AutoSuggestBox`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`, `core/controls/scrolling`, `core/controls/text`, `core/controls/overlays`
- C++ today: selection.hpp/.cpp (Selector, ListBox, ComboBox, ComboDropDown, ItemsControl, ItemsRepeater, TabControl, TabItem, TreeView, SearchBox, AutoSuggestBox)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Selector
  - [x] ComboBox
  - [x] SelectorItemCollection
  - [x] ItemsControl
  - [x] ItemsRepeater
  - [x] ListBox
  - [x] ComboDropDownList
  - [x] TabControl
  - [x] TabItem
  - [x] TreeView
  - [x] SearchBox
  - [x] AutoSuggestBox

#### `core/controls/text`  ·  DONE  ·  ≈10 KB of C#
- C# source: `iUI.Core/Controls/Controls.cs::TextBox,NumberBox,PasswordBox`; `iUI.Core/Controls/AdvancedControls.cs::RichEditBox`
- depends on: the common UI base (18 lower modules, see manifest) + `core/controls/basic`, `core/controls/scrolling`, `core/services`
- C++ today: text_box.hpp/.cpp (UTF-8 TextBox + IME + undo/redo + clipboard, NumberBox, PasswordBox, RichEditBox)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] TextBox
  - [x] NumberBox
  - [x] PasswordBox
  - [x] RichEditBox

#### `core/diagnostics`  ·  DONE  ·  ≈1 KB of C#
- C# source: `iUI.Core/Diagnostics/UITrace.cs`
- depends on: `core/base`
- C++ today: ui_trace.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] UITrace
- notes: Used by Window for message tracing; header-light.

#### `core/docking/model`  ·  DONE  ·  ≈13 KB of C#
- C# source: `iUI.Core/Docking/Docking.cs::DockSide,Docker,DockLocation,DockGroup,DockSite,FloatingDocker,DockManager`
- depends on: `core/base`, `core/visual`, `core/window`
- C++ today: dock_model.hpp/.cpp (DockManager + JSON layout persistence)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] DockSide
  - [x] Docker
  - [x] DockLocation
  - [x] DockGroup
  - [x] DockSite
  - [x] FloatingDocker
  - [x] DockManager

#### `core/docking/view`  ·  DONE  ·  ≈28 KB of C#
- C# source: `iUI.Core/Docking/Docking.cs::DockHost,DockTabStrip,DockTab,DockHeaderButton,DockGrip,DockCollapsedStrip`
- depends on: the common UI base (18 lower modules, see manifest) + `core/docking/model`, `core/controls/basic`, `core/window`
- C++ today: dock_view.hpp/.cpp (DockHost, DockTabStrip, DockTab, DockHeaderButton, DockGrip, DockCollapsedStrip)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] DockHost
  - [x] DockTabStrip
  - [x] DockTab
  - [x] DockHeaderButton
  - [x] DockGrip
  - [x] DockCollapsedStrip

#### `core/input/cursor`  ·  DONE  ·  ≈5 KB of C#
- C# source: `iUI.Core/Input/Cursor.cs`
- depends on: `core/base`, `core/input/types`
- C++ today: cursor.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] StandardCursor
  - [x] Cursor
- notes: Logical cursor -> native handle goes through ICursorHandleProvider (already in the contract).

#### `core/input/navigation`  ·  DONE  ·  ≈3 KB of C#
- C# source: `iUI.Core/Input/Navigation.cs`; `iUI.Core/Input/Interaction.cs`
- depends on: `core/base`, `core/visual`, `core/input/types`, `core/input/routing`
- C++ today: navigation.hpp/.cpp (KeyboardNavigation, AccessKeyManager, FocusNavigation, PointerDeviceState, PointerManager)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] KeyboardNavigation
  - [x] AccessKeyManager
  - [x] FocusNavigation
  - [x] PointerDeviceState
  - [x] PointerManager

#### `core/input/routing`  ·  DONE  ·  ≈14 KB of C#
- C# source: `iUI.Core/Input/InputManager.cs`; `iUI.Core/Input/VisualInput.cs`; `iUI.Core/Input/TextInputAssembler.cs`
- depends on: `core/base`, `core/visual`, `core/input/types`
- C++ today: input.hpp/.cpp (focus, capture, hover, click counting, tunnel/bubble, TextInputAssembler)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] FocusManager
  - [x] MouseCaptureManager
  - [x] ClickCounter
  - [x] PointerActivityKind
  - [x] PointerActivityEventArgs
  - [x] InputManager
  - [x] Visual
  - [x] TextInputAssembler

#### `core/input/types`  ·  DONE  ·  ≈11 KB of C#
- C# source: `iUI.Core/Input/InputTypes.cs`
- depends on: `core/base`
- C++ today: input_types.hpp/.cpp (Keys, ModifierKeys, PointerPoint, KeyGesture, event args)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Keys
  - [x] ModifierKeys
  - [x] PointerButton
  - [x] PointerButtons
  - [x] PointerKind
  - [x] RoutingStrategy
  - [x] RoutedEventArgs
  - [x] KeyEventArgs
  - [x] PointerPoint
  - [x] PointerEventArgs
  - [x] TextInputEventArgs
  - [x] FocusEventArgs
  - [x] PointerCaptureChangedEventArgs
  - [x] KeyGesture

#### `core/layout/panels`  ·  DONE  ·  ≈10 KB of C#
- C# source: `iUI.Core/Layout/Layout.cs`; `iUI.Core/Controls/Panels.cs`
- depends on: `core/base`, `core/property`, `core/visual`
- C++ today: panels.hpp/.cpp (IElementFactory, LayoutPanel, GridLength, Grid, Canvas, Dock, DockPanel, WrapPanel, VirtualizingStackPanel)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] IElementFactory
  - [x] LayoutPanel
  - [x] StackPanel
  - [x] GridLength
  - [x] Grid
  - [x] Canvas
  - [x] Dock
  - [x] DockPanel
  - [x] WrapPanel
  - [x] VirtualizingStackPanel
  - [x] StackPanel
  - [x] Grid
  - [x] Canvas
  - [x] DockPanel
  - [x] WrapPanel
  - [x] GridLength
  - [x] ClipboardBuffer

#### `core/layout/text_layout`  ·  DONE  ·  ≈10 KB of C#
- C# source: `iUI.Core/Layout/TextLayout.cs::TextLayoutOptions,TextRange,TextLine,CaretGeometry,TextLayoutResult,TextLayoutEngine`
- depends on: `core/base`, `core/text`
- C++ today: text_layout.hpp/.cpp (UTF-8 aware layout, wrapping, hit-test, selection rects)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] TextLayoutOptions
  - [x] TextRange
  - [x] TextLine
  - [x] CaretGeometry
  - [x] TextLayoutResult
  - [x] TextLayoutEngine

#### `core/platform`  ·  DONE  ·  ≈8 KB of C#
- C# source: `iUI.Core/Platform/IPlatform.cs`; `iUI.Core/Platform/IRenderBackend.cs`; `iUI.Core/Platform/IWindowHost.cs`; `iUI.Core/Platform/PlatformServiceInterfaces.cs`; `iUI.Core/Platform/PlatformServices.cs`; `iUI.Core/Platform/Headless.cs`
- depends on: `core/base`, `core/rendering/display_list`, `core/input/types`, `core/text`
- C++ today: platform.hpp/.cpp (connector contract + ITextOutlineProvider + headless defaults)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] IPlatform
  - [x] IRenderBackend
  - [x] IWindowHost
  - [x] IClipboardBackend
  - [x] FileFilter
  - [x] IFileDialogService
  - [x] MessageButtons
  - [x] MessageIcon
  - [x] MessageResult
  - [x] IMessageService
  - [x] IScreenService
  - [x] ICursorHandleProvider
  - [x] IFontCatalog
  - [x] ITextOutlineProvider
  - [x] ISystemSpellChecker
  - [x] PlatformServices
  - [x] HeadlessWindowHost
  - [x] HeadlessScreenService
  - [x] HeadlessMessageService
  - [x] HeadlessFileDialogService

#### `core/property`  ·  DONE  ·  ≈2 KB of C#
- C# source: `iUI.Core/CoreSupport.cs`
- depends on: `core/base`
- C++ today: property.hpp/.cpp (DependencyProperty, PropertyMetadata, TypedProperty<T>, DependencyPropertyChangedEventArgs)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] DependencyProperty
  - [x] PropertyMetadata
  - [x] DependencyPropertyChangedEventArgs

#### `core/rendering/display_list`  ·  DONE  ·  ≈1 KB of C#
- C# source: `iUI.Core/Rendering/Rendering.cs::DrawCommandKind,DrawCommand,DisplayList`
- depends on: `core/base`
- C++ today: display_list.hpp (header-only)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] DrawCommandKind
  - [x] DrawCommand
  - [x] DisplayList

#### `core/rendering/drawing`  ·  DONE  ·  ≈16 KB of C#
- C# source: `iUI.Core/Rendering/DrawingContext.cs`
- depends on: `core/base`, `core/rendering/display_list`
- C++ today: drawing.hpp/.cpp (IRenderable, FillRule, UiMetrics, PathData, DrawingContext)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] IRenderable
  - [x] FillRule
  - [x] UiMetrics
  - [x] PathData
  - [x] DrawingContext

#### `core/rendering/fonts`  ·  DONE  ·  ≈3 KB of C#
- C# source: `iUI.Core/Rendering/InstalledFonts.cs`; `iUI.Core/Rendering/TextOutlines.cs`
- depends on: `core/base`, `core/platform`, `core/text`
- C++ today: fonts.hpp/.cpp (InstalledFonts, TextOutlines)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] InstalledFonts
  - [x] TextOutlines

#### `core/rendering/icons`  ·  DONE  ·  ≈126 KB of C#
- C# source: `iUI.Core/Rendering/Icons.cs`; `iUI.Core/Rendering/IconRasterizer.cs`
- depends on: `core/base`, `core/rendering/drawing`
- C++ today: icons.hpp, icons.cpp, icon_data.cpp (217 generated icons), icon_rasterizer.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] IconLayer
  - [x] IconDefinition
  - [x] Icons
  - [x] IconRasterizer

#### `core/rendering/renderers`  ·  DONE  ·  ≈16 KB of C#
- C# source: `iUI.Core/Rendering/Rendering.cs::CompositorDiagnosticsSnapshot,CompositorDiagnostics,IVisualRenderer,IControlRenderer,RendererRegistry,DisplayListBuilder`
- depends on: `core/base`, `core/visual`, `core/rendering/display_list`, `core/rendering/drawing`, `core/styling/templates`
- C++ today: renderers.hpp/.cpp (CompositorDiagnostics, IVisualRenderer, IControlRenderer, RendererRegistry, DisplayListBuilder)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] CompositorDiagnosticsSnapshot
  - [x] CompositorDiagnostics
  - [x] IVisualRenderer
  - [x] IControlRenderer
  - [x] RendererRegistry
  - [x] DisplayListBuilder

#### `core/services`  ·  DONE  ·  ≈3 KB of C#
- C# source: `iUI.Core/Services.cs::InMemoryClipboard,Clipboard,ServiceProvider`
- depends on: `core/base`, `core/platform`
- C++ today: clipboard.hpp/.cpp, service_provider.hpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] InMemoryClipboard
  - [x] Clipboard
  - [x] ServiceProvider

#### `core/styling/templates`  ·  DONE  ·  ≈9 KB of C#
- C# source: `iUI.Core/Styling/Styling.cs`; `iUI.Core/Styling/ControlTemplateSystem.cs`; `iUI.Core/Styling/FluentTemplates.cs`
- depends on: `core/base`, `core/property`, `core/visual`, `core/styling/theme`, `core/rendering/drawing`
- C++ today: templates.hpp/.cpp (Style, Setter, ThemeManager, ControlTemplate, DataTemplate, VisualStateManager, TemplateManager, ButtonColors, FluentTemplates)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] ResourceDictionary
  - [x] Setter
  - [x] Style
  - [x] ThemeManager
  - [x] ControlTemplate
  - [x] DataTemplate
  - [x] VisualStateGroup
  - [x] VisualStateManager
  - [x] TemplatePartAttribute
  - [x] TemplateVisualStateAttribute
  - [x] TemplateManager
  - [x] ThemeResources
  - [x] FluentTemplates
  - [x] ButtonColors
  - [x] State

#### `core/styling/theme`  ·  DONE  ·  ≈5 KB of C#
- C# source: `iUI.Core/Styling/Theme.cs`; `iUI.Core/Styling/ThemeService.cs`; `iUI.Core/Controls/ProControls.cs::ProTheme`
- depends on: `core/base`, `core/property`
- C++ today: theme.hpp/.cpp (ResourceDictionary, ThemeResourceHost, ThemeResource, ThemeProfile, ThemeService, SystemThemes, ProTheme)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] ThemeResourceHost
  - [x] ThemeResource
  - [x] ThemeVariant
  - [x] DensityMode
  - [x] ThemeProfile
  - [x] ThemeService
  - [x] SystemThemes
  - [x] ProTheme

#### `core/text`  ·  DONE  ·  ≈4 KB of C#
- C# source: `iUI.Core/Layout/TextLayout.cs::ITextMeasurer,EstimatedTextMeasurer,IShapedTextMeasurer,TextMeasurement,FontLineMetrics`
- depends on: `core/base`
- C++ today: text.hpp/.cpp (measurer interfaces, FontLineMetrics, IShapedTextMeasurer, estimator)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] ITextMeasurer
  - [x] EstimatedTextMeasurer
  - [x] IShapedTextMeasurer
  - [x] TextMeasurement
  - [x] FontLineMetrics

#### `core/visual`  ·  DONE  ·  ≈13 KB of C#
- C# source: `iUI.Core/Core.cs::Visual,ContainerVisual,RectangleVisual,TextVisual`; `iUI.Core/VisualProperties.cs`
- depends on: `core/base`, `core/property`, `core/rendering/drawing`, `core/rendering/display_list`, `core/input/types`
- C++ today: visual.hpp/.cpp (Visual + DependencyProperty store/inheritance, Control, StackPanel, RectangleVisual, TextVisual)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Visual
  - [x] ContainerVisual
  - [x] RectangleVisual
  - [x] TextVisual
  - [x] Visual
- notes: visual.cpp also uses input/routing and window (Visual <-> Window is circular at .cpp level only; headers stay acyclic).

#### `core/window`  ·  DONE  ·  ≈25 KB of C#
- C# source: `iUI.Core/Windowing/Window.cs`; `iUI.Core/Windowing/WindowEvents.cs`; `iUI.Core/Windowing/WindowTypes.cs`; `iUI.Core/Windowing/DocumentPrompts.cs`; `iUI.Core/Windowing/FileDialogService.cs`
- depends on: `core/base`, `core/visual`, `core/input/types`, `core/input/routing`, `core/platform`, `core/app`
- C++ today: window.hpp/.cpp, document_prompts.hpp/.cpp (Window, placement math + store, DocumentPrompts, FileDialogService, Application)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Window
  - [x] FileDropEventArgs
  - [x] WindowExceptionEventArgs
  - [x] WindowFrameChange
  - [x] WindowFrameEventArgs
  - [x] WindowKind
  - [x] WindowStartupLocation
  - [x] ShutdownMode
  - [x] WindowOptions
  - [x] PixelRect
  - [x] WindowPlacementMath
  - [x] WindowPlacementStore
  - [x] Entry
  - [x] SaveChoice
  - [x] DocumentPrompts
  - [x] FileDialogService

#### `media/audio`  ·  DONE  ·  ≈31 KB of C#
- C# source: `iUI.Domains.Media/Audio/Fader.cs`; `iUI.Domains.Media/Audio/Knob.cs`; `iUI.Domains.Media/Audio/LevelMeter.cs`; `iUI.Domains.Media/Audio/MeterBallistics.cs`; `iUI.Domains.Media/Audio/PeakPyramid.cs`; `iUI.Domains.Media/Audio/WaveformSources.cs`; `iUI.Domains.Media/Audio/WaveformView.cs`
- depends on: `media/base`, `media/parameters`, `media/threading`, `media/time`
- C++ today: audio.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Fader
  - [x] Knob
  - [x] LevelMeter
  - [x] MeterBallistics
  - [x] PeakPyramid
  - [x] IWaveformSource
  - [x] MemoryWaveformSource
  - [x] WaveformView

#### `media/base`  ·  DONE  ·  ≈17 KB of C#
- C# source: `iUI.Domains.Media/Abstractions/Geometry.cs`; `iUI.Domains.Media/Abstractions/IDrawingContext.cs`; `iUI.Domains.Media/Abstractions/Input.cs`; `iUI.Domains.Media/Abstractions/MediaTheme.cs`; `iUI.Domains.Media/Abstractions/MediaWidget.cs`; `iUI.Domains.Media/Hosting/IuiDrawingContext.cs`; `iUI.Domains.Media/Hosting/MediaWidgetHost.cs`
- depends on: `core/visual`, `core/text`, `core/base`
- C++ today: types.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Orientation
  - [x] PointF
  - [x] SizeF
  - [x] RectF
  - [x] ColorF
  - [x] TextAlign
  - [x] IVideoFrame
  - [x] IDrawingContext
  - [x] ModifierKeys
  - [x] PointerButton
  - [x] Key
  - [x] PointerArgs
  - [x] KeyArgs
  - [x] MediaTheme
  - [x] MediaWidget
  - [x] IuiDrawingContext
  - [x] MediaWidgetHost
  - [x] RgbaSurfaceFrame
- notes: Adapter layer removed by design: media widgets derive from Control and draw into DrawingContext directly.

#### `media/parameters`  ·  DONE  ·  ≈7 KB of C#
- C# source: `iUI.Domains.Media/Parameters/ParameterWidget.cs`; `iUI.Domains.Media/Parameters/ValueMapping.cs`
- depends on: `media/base`
- C++ today: parameters.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] ParameterWidget
  - [x] IValueMapping
  - [x] LinearMapping
  - [x] LogMapping
  - [x] PowerMapping
  - [x] PiecewiseMapping
  - [x] ParameterRange

#### `media/threading`  ·  DONE  ·  ≈2 KB of C#
- C# source: `iUI.Domains.Media/Threading/LevelBridge.cs`; `iUI.Domains.Media/Threading/SpscRingBuffer.cs`
- depends on: (nothing)
- C++ today: threading.hpp (header-only)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] LevelBridge
  - [x] SpscRingBuffer

#### `media/time`  ·  DONE  ·  ≈14 KB of C#
- C# source: `iUI.Domains.Media/Time/FrameRate.cs`; `iUI.Domains.Media/Time/PlaybackClock.cs`; `iUI.Domains.Media/Time/TimeRuler.cs`; `iUI.Domains.Media/Time/TimeViewport.cs`
- depends on: `media/base`
- C++ today: time.hpp/.cpp (drop-frame timecode, viewport, ruler, clock)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] FrameRate
  - [x] Timecode
  - [x] PlaybackClock
  - [x] TimeRuler
  - [x] TimeViewport
  - [x] TimeViewportGestures

#### `media/transport`  ·  DONE  ·  ≈7 KB of C#
- C# source: `iUI.Domains.Media/Transport/TransportBar.cs`
- depends on: `media/base`, `media/time`
- C++ today: transport.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] TimeDisplayMode
  - [x] TransportBar

#### `media/video`  ·  DONE  ·  ≈6 KB of C#
- C# source: `iUI.Domains.Media/Video/VideoLayout.cs`; `iUI.Domains.Media/Video/VideoSurface.cs`
- depends on: `media/base`
- C++ today: video.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] VideoFitMode
  - [x] VideoLayout
  - [x] VideoSurface

#### `platform/win32`  ·  DONE  ·  ≈7 KB of C#
- C# source: `iUI.Platform.Windows/Win32InputTranslator.cs`; `iUI.Platform.Windows/Win32WindowStyles.cs`; `iUI.Platform.Windows/Win32Support.cs`
- depends on: `core/base`, `core/input/types`, `core/window`, `core/rendering/display_list`
- C++ today: translator, native_commands (display list -> native ABI), window_styles (pure part; tested on any OS)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Win32InputTranslator
  - [x] WindowStyles
  - [x] RegionRects
  - [x] WindowMessageEventArgs

#### `platform/win32/host`  ·  DONE  ·  ≈88 KB of C#
- C# source: `iUI.Platform.Windows/Win32WindowHost.cs`; `iUI.Platform.Windows/Win32Platform.cs`; `iUI.Platform.Windows/Win32Clipboard.cs`; `iUI.Platform.Windows/Win32CursorProvider.cs`; `iUI.Platform.Windows/Win32FileDialogService.cs`; `iUI.Platform.Windows/Win32FontCatalog.cs`; `iUI.Platform.Windows/Win32MessageService.cs`; `iUI.Platform.Windows/Win32ScreenService.cs`; `iUI.Platform.Windows/DirectWriteTextMeasurer.cs`; `iUI.Platform.Windows/NativeD3DRenderer.cs`; `iUI.Platform.Windows/Interop/NativeMethods.cs`; `iUI.Platform.Windows/Interop/WindowNative.cs`
- depends on: `platform/win32`
- C++ today: host/: HWND host, renderer glue, services (built and linked on MSVC x64)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Win32WindowHost
  - [x] Win32Platform
  - [x] WindowsClipboard
  - [x] Win32ClipboardBackend
  - [x] Win32CursorProvider
  - [x] BITMAPINFOHEADER
  - [x] ICONINFO
  - [x] Win32FileDialogService
  - [x] Win32FontCatalog
  - [x] Win32MessageService
  - [x] Win32ScreenService
  - [x] DirectWriteTextMeasurer
  - [x] NativeD3DRenderer
  - [x] NativeMethods
  - [x] WndProc
  - [x] WNDCLASSEX
  - [x] MSG
  - [x] POINT
  - [x] RECT
  - [x] OPENFILENAME
  - [x] PAINTSTRUCT
  - [x] TRACKMOUSEEVENT
  - [x] POINTER_INFO
  - [x] POINTER_PEN_INFO
  - [x] WindowNative
  - [x] RECT
  - [x] POINT
  - [x] MONITORINFO
  - [x] WINDOWPLACEMENT
  - [x] DropNative

#### `platform/win32/host/ime_candidate`  ·  DONE  ·  ≈0 KB of C#
- depends on: `platform/win32/host`
- C++ today: ime_candidate.hpp/.cpp (Win32ImeCandidateHelper + Win32CustomCursor)

#### `platform/win32/host/spell_checker`  ·  DONE  ·  ≈6 KB of C#
- C# source: `iUI.Platform.Windows/WindowsSpellChecker.cs`
- depends on: `platform/win32/host`
- C++ today: windows_spell_checker.hpp/.cpp (ISpellChecker COM)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] WindowsSpellChecker

#### `platform/win32/host/splash`  ·  DONE  ·  ≈12 KB of C#
- C# source: `iUI.Platform.Windows/SplashScreen.cs`
- depends on: `platform/win32/host`
- C++ today: splash_screen.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] SplashTheme
  - [x] SplashOptions
  - [x] SplashScreen

#### `platform/win32/host/text_outlines`  ·  DONE  ·  ≈1 KB of C#
- C# source: `iUI.Platform.Windows/DirectWriteOutlineProvider.cs`
- depends on: `platform/win32/host`
- C++ today: directwrite_outline_provider.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] DirectWriteOutlineProvider

#### `publishing/accessibility`  ·  DONE  ·  ≈1 KB of C#
- C# source: `iUI.Domains.Publishing/Accessibility/DocumentAccessibility.cs`
- depends on: `core/accessibility/peers`, `publishing/canvas`
- C++ today: document_accessibility.hpp/.cpp (DocumentAccessibility)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] DocumentAccessibility

#### `publishing/canvas`  ·  DONE  ·  ≈11 KB of C#
- C# source: `iUI.Domains.Publishing/Controls/CanvasHost.cs`
- depends on: `core/controls/scrolling`, `core/rendering/drawing`, `core/input/routing`
- C++ today: canvas_host.hpp/.cpp (CanvasPointerEventArgs, CanvasRenderContext, ICanvasScene, CanvasHost)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] CanvasPointerAction
  - [x] CanvasPointerEventArgs
  - [x] CanvasRenderContext
  - [x] ICanvasScene
  - [x] CanvasHost

#### `publishing/color`  ·  DONE  ·  ≈31 KB of C#
- C# source: `iUI.Domains.Publishing/Controls/ColorControls.cs`; `iUI.Domains.Publishing/Controls/PublishingControls.cs::ColorSwatch,PaletteColorEventArgs,ColorPalette,ColorMath,ColorMixer`
- depends on: `core/controls/basic`, `core/controls/range`, `core/rendering/drawing`
- C++ today: color_controls.hpp/.cpp (ColorMath, ColorDrawing, ColorSlider, SwatchGrid, ColorCompareChip, ColorWheel, ColorPalette, ColorMixer)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] ColorSlider
  - [x] SwatchItem
  - [x] SwatchEventArgs
  - [x] SwatchGrid
  - [x] ColorCompareChip
  - [x] ColorWheel
  - [x] ColorDrawing
  - [x] ColorSwatch
  - [x] PaletteColorEventArgs
  - [x] ColorPalette
  - [x] ColorMath
  - [x] ColorMixer

#### `publishing/dialogs`  ·  DONE  ·  ≈0 KB of C#
- C# source: `iUI.Domains.Publishing/Services/DocumentFileDialogs.cs`
- depends on: `core/window`
- C++ today: document_file_dialogs.hpp/.cpp
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] DocumentFileDialogs

#### `publishing/rulers`  ·  DONE  ·  ≈6 KB of C#
- C# source: `iUI.Domains.Publishing/Controls/PublishingControls.cs::TickKind,RulerTick,Ruler`
- depends on: `publishing/units`, `core/controls/basic`
- C++ today: rulers.hpp/.cpp (TickKind, RulerTick, Ruler with 1-2-5 adaptive ticks + guide drag)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] TickKind
  - [x] RulerTick
  - [x] Ruler

#### `publishing/spelling`  ·  DONE  ·  ≈10 KB of C#
- C# source: `iUI.Domains.Publishing/Services/SpellChecker.cs`; `iUI.Domains.Publishing/Controls/SpellingBar.cs`
- depends on: `core/controls/text`, `core/controls/overlays`, `core/platform`
- C++ today: spelling.hpp/.cpp (SpellChecker, SpellingHit, SpellingBar)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Misspelling
  - [x] SpellChecker
  - [x] SpellingBar

#### `publishing/units`  ·  DONE  ·  ≈12 KB of C#
- C# source: `iUI.Domains.Publishing/Controls/PublishingControls.cs::Unit,UnitConverter,UnitSpinBox,SpinArrowButton`
- depends on: `core/controls/text`, `core/controls/range`
- C++ today: units.hpp/.cpp (Unit, UnitConverter + expression parser, UnitSpinBox, SpinArrowButton)
- types (ticked = covered by the C++ port; unticked = gap):
  - [x] Unit
  - [x] UnitConverter
  - [x] UnitSpinBox
  - [x] SpinArrowButton

## 6. Folder map of this codebase (status per module)

```
iui/
    core/
        accessibility/
            core/  [done]
            peers/  [done]
        animation/
            composition/  [done]
            timeline/  [done]
        app/  [done]
        base/  [done]
        binding/  [done]
        commands/
            core/  [done]
            workspace/  [done]
        controls/
            basic/  [done]
            dialogs/  [done]
            menus/  [done]
            navigation/  [done]
            overlays/  [done]
            pickers/  [done]
            pro/  [done]
            range/  [done]
            scrolling/  [done]
            selection/  [done]
            text/  [done]
        diagnostics/  [done]
        docking/
            model/  [done]
            view/  [done]
        input/
            cursor/  [done]
            navigation/  [done]
            routing/  [done]
            types/  [done]
        layout/
            panels/  [done]
            text_layout/  [done]
        platform/  [done]
        property/  [done]
        rendering/
            display_list/  [done]
            drawing/  [done]
            fonts/  [done]
            icons/  [done]
            renderers/  [done]
        services/  [done]
        styling/
            templates/  [done]
            theme/  [done]
        text/  [done]
        visual/  [done]
        window/  [done]
    media/
        audio/  [done]
        base/  [done]
        parameters/  [done]
        threading/  [done]
        time/  [done]
        transport/  [done]
        video/  [done]
    platform/
        win32/  [done]
            host/  [done]
                ime_candidate/  [done]
                spell_checker/  [done]
                splash/  [done]
                text_outlines/  [done]
    publishing/
        accessibility/  [done]
        canvas/  [done]
        color/  [done]
        dialogs/  [done]
        rulers/  [done]
        spelling/  [done]
        units/  [done]
```

Each module path above exists twice: `include/iui/<path>/` (headers) and `src/<path>/` (sources).

## 7. Coverage statement

All 449 public/internal C# types in the 5 projects are assigned to exactly one module (`gen_port.py --check` fails otherwise). Not covered by the manifest on purpose: the native renderer DLL (`native/windows`, shared by both codebases through its C ABI), `GlobalUsings.cs`, and the C# test projects (their cases are ported module by module).
