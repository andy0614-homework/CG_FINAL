<!-- source: https://m3.material.io/components/time-pickers/guidelines -->

Time pickers
Time pickers help people select and set a specific time
Resources
flutter
Overview
Specs
Guidelines
Accessibility
On this page
Usage
Customization
Placement
Adaptive design
Behavior

Use the time picker that best complements the available space and existing interaction patterns:

Scroll time picker

Input time picker

Dial input picker

Usage

Time pickers are used to enter a specific time value, usually hours and minutes. They can be placed inline with other content, on surfaces like bottom sheets, side sheets, menus, or in modal dialogs. Whenever possible, place time pickers inline so surrounding content remains visible.

Time pickers can be used for a wide range of use cases, like:

Setting an alarm

Scheduling a meeting

Choosing a time range

There are three time pickers: scroll, input, and dial.

A scroll time picker can be used inline to set an alert

Scroll time picker

The scroll time picker is a compact way to select time. It’s best placed inline with other content, but can also be used on surfaces like a sheet, menu, or modal dialog.

Use scroll time pickers instead of dial pickers when you want people to see surrounding content.

Scroll time pickers can toggle to input time pickers.

A scroll time picker for a 12-hour clock, with AM/PM selector visible

Input time picker

The input time picker uses keyboard entry to input time. Similar to scroll time picker, it can be used inline or modal, on any kind of surface.

Both the dial and scroll time pickers are built to toggle to input time pickers to ensure accessible time entry.

Input selector for a 12-hour clock, with AM/PM selector

Dial time picker

Dial time pickers are the most engaging way to select time, but they take up the most space, and are only available in modal dialogs, not inline.

Avoid using dial time pickers for granular time selection, such as milliseconds for a stopwatch application.

Dial time pickers can toggle to input time pickers.

When using a 12-hour clock for dial select, numbers only appear in the outer ring

Toggling to input selector

The input selector can be toggled from either the dial or scroll selector using the keyboard icon button.

Toggle back to dial picker with a clock icon. Toggle back to scroll picker with a swipe icon.

Selecting the keyboard icon switches to direct input. Selecting the dial icon switches back to dial input.

24-hour time selection

The time picker should auto-adjust to 24-hour time settings, removing the AM and PM buttons, and adding the inner dial. For dial picker, time moves from 0-11 on the outer dial, switches to 12-23 on the inner dial, and returns to 00 on the outer dial for the 24th hour.

24-hour scroll and input time pickers have no AM and PM buttons

24-hour dial time picker has no AM and PM buttons, and has an inner dial

Alternate time selection components

Only use time pickers when any time can be chosen, down to the minute. If people only need to choose from preset times or intervals, consider using a simpler, smaller component like a button group, menu, or combo box.

**Do:**

Use button groups when certain time options are unavailable

**Do:**

Use menus or combo boxes when time options are limited and part of a range

Customization
Text & containers

Typography can be customized for more expressive time selection experiences, such as stretching, narrowing, and rounding the text.

When using narrower and larger typography, use taller scroll field heights so the surrounding options are at least half-visible.

Adjust scroll field container height when increasing size of typography

Color

When customizing color, make sure both active and inactive values maintain the required contrast ratio with the scroll field background.

When customizing color, maintain proper contrast between the numerals and scroll field

Container (modal)

When in a modal dialog, the time picker container should always be visible, appearing above other screen elements in front of a scrim.

The container usually isn’t needed when inline with other content.

Input time picker modal (with a container)

Input time picker inline (without a container)

Input toggle button

An icon button must be present to toggle from a dial or scroll time picker to an input time picker.

If not using the built-in toggle, make sure a toggle is placed nearby.

**Don't:**

Don’t remove the built-in toggle button from dial or scroll time pickers without providing another way to toggle

Placement
Inline

Whenever possible, place time pickers inline with content, rather than as a modal dialog. This makes it much easier for people to reference other content on the page when making their decision.

Inline time pickers can be shown and hidden to preserve space when not in use

Menus

On touch devices, when time pickers can't be placed inline, consider using a scroll time picker in a menu.

If inline layout is not possible, use a menu to fully display the time picker

Modals

Time pickers can be in modal dialogs above a scrim. However, modals should be used rarely, when the UI is too cluttered for more components.

Dial time pickers are only available in modals.

Modals block all other actions when active, though can save space in a busy UI

Adaptive design

Scroll and input time pickers can resize to fit the container they’re placed in. Each field should resize evenly.

Scroll fields should expand in larger panes to allow for larger tap targets

Dial time pickers should swap orientation or variant depending on the breakpoint and available vertical space. Avoid adding scrolling to dial time pickers.

For example:

At larger breakpoints with more space, swap from the vertical to horizontal dial time picker

When vertical space is reduced, like rotating a phone, swap to the landscape dial picker to avoid scrolling or cutting off the dial

When vertical space is very limited, or the interface is zoomed in, swap from dial to a scroll or input time picker

**Don't:**

Don’t cut off the dial time picker. Instead, swap to horizontal orientation, or to another time picker.

Behavior
Scroll time pickers

Swipe the scroll fields to select a time value. Values snap into place when released.

Tap the inactive value above or below to navigate to it.

The keyboard icon swaps the component to an input time picker.

The scroll time picker supports both scrolling and direct input

Dial time pickers

When the dial time picker is opened, the hour field is selected by default. Once hour is selected by dial, the minutes field will activate to then select minutes by dial.

Selecting either field will reactivate the corresponding dial to select another option.

The keyboard icon swaps the component to an input time picker.

The dial time picker supports both direct and dial input

Input time picker

Select a text field to activate the keyboard entry and input a time value.

Errors should appear below the time picker, and highlight the invalid field with an error color scheme.

The swipe icon allows the input selector to switch to scroll selector

Modals & motion

When appearing in a modal, time pickers use appearing and disappearing transitions similar to dialogs.

The OK button confirms the selection and closes the modal. The Cancel button, and interacting on the scrim, dismisses the changes and closes the modal.

OK or Cancel closes the modal
