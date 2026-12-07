<!-- source: https://m3.material.io/components/scroll-fields/guidelines -->

Scroll fields
Scroll fields select different units of measurement
Resources
Overview
Specs
Guidelines
Accessibility
On this page
Usage
Anatomy
Behavior
Sizing
Placement
Adaptive design

Scroll fields provide a flexible, focused way for people to input or adjust specific measurements and numeric values

Usage

Scroll fields are an expressive way to select from a list of options. They're best used for numbers, but can be customized to many different use cases.

Scroll fields are best used for choosing from a list of numbers

Scroll fields can be used for time selection, as well as other units of measurement like distance, weight, or temperature.

Temperature can be set through paired scroll fields

Use scroll fields alongside other controls, like button groups, to set more specific filters or add greater choice.

If using scroll fields to choose time, use a time picker instead.

Scroll fields can be used along with options for day to add precision

Multiple scroll fields can be placed side by side. If each scroll field is tracking a different value, clearly label each field.

Add labels to scroll fields affecting different values

Support keyboard input

For accessibility, scroll fields should have an option to swap to text input for keyboard users. Place this button near the scroll field.

In scroll time pickers, this button is built-in.

When scroll fields are present, the keyboard icon allows switching to text input

Anatomy

The scroll field has different parts that can be customized.

Scroll field container

Inactive value

Active value

Selected scroll field container with highlight

Selected active value

Cursor

Behavior
Scrolling

To scroll between values in a field, swipe the field, or tap the inactive value above or below to navigate to it.

Scroll through values by swiping or tapping the inactive values

Motion

Scrolled items snap to always be vertically centered. The active value is darker with an increased font size.

The item in the center of the container snaps into place

Input behavior

When text input is selected, the numeric or standard keyboard can be used to select values.

For strings, the selection should auto-complete based on the initial character entered.

Any errors should appear below the scroll fields, and should highlight the incorrect value.

Choosing text input swaps the focused scroll field to a text field

Sizing

Material recommends only using up to four digits in scroll fields. However, more digits can still be added as needed. There are three size options with their own minimum widths:

Small (1-2 digits): 100dp

Medium (3 digits): 144dp

Large (4 digits): 186dp

Small (1-2 digits)

Medium (3 digits)

Large (4 digits)

Avoid very long lists in scroll fields, such as consecutive numbers with five or more digits. Values should be quick to scroll to.

To avoid excessive scrolling time, add intervals between values, or use a different component for precise entry, like a text field.

**Don't:**

Using five or more digits implies a long scroll time, unless values aren’t consecutive

Placement
Inline is preferred

Whenever possible, place scroll fields inline with content. When scroll fields are inline, people can easily see surrounding content.

Inline scroll fields are ideal for multiple values that should be set together, like ISO, shutter speed, and aperture camera settings

Non-modal dialog

When scroll fields can’t be placed inline, use a popup container like a non-modal dialog.

When space is limited, scroll fields can be placed in a non-modal dialog

Modal dialog

Modal dialogs should be used rarely, when the UI is too cluttered for a non-modal dialog.

exclamation
Caution

Scroll fields can be placed in modals if needed

Adaptive design

On larger screens, consider increasing scroll field height and width to more comfortably fill the containers they’re placed within.

A taller and wider scroll field better fits the larger layout

Customizations

Scroll fields can be customized to have a fixed size, or to adapt in size depending on the space they’re placed in. To preserve usability:

Visually crop inactive values to indicate that more values are available by scrolling

Corner radius shouldn't be less than 16dp

Scroll fields are customizable to fit panes of any size
