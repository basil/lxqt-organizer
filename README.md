# LXQt Organizer

## Overview

LXQt Organizer is a Qt lightweight personal information manager.

It is maintained by the LXQt project but can be used independently from this
desktop environment.

![](lxqt-organizer-070.png)

### Compiling source code

Compiling from source provides the latest version.  

```
cmake -B build -S .
cmake --build build
cmake --install build
```

### Dependencies

Runtime dependencies are [liblxqt](https://github.com/lxqt/liblxqt), qtmultimedia and qtsvg.
Additional build dependencies are CMake, [lxqt-build-tools](https://github.com/lxqt/lxqt-build-tools), qt6-tools and optionally Git to pull latest VCS checkouts.

## Versioning

[SemVer](http://semver.org/) is used for versioning. The version number has the form 0.0.0 representing major, minor and bug fix changes. Currently at 0.7.4.

## Roadmap

- [ ] Vdir storage
  - [ ] Vdir calendar storage
  - [ ] Vdir address book storage
  - [ ] iCalendar .ics parsing/serialization
  - [ ] Atomic writes and etags
  - [ ] Vdir etag and item-state cache review after per-vdir scheduling
  - [ ] Read-only calendars
  - [ ] Unavailable collections
  - [ ] Move between calendars
- [ ] Multiple collections
  - [ ] Multiple calendars visible at once
  - [ ] Multiple address books
  - [ ] Side panel
  - [ ] Discovery
  - [ ] Default calendar and address book selection
  - [ ] Metadata editing
  - [ ] Rename
  - [ ] Per-calendar color
  - [ ] Per-calendar visibility
- [ ] User interface
  - [ ] Toolbar
  - [ ] Menu
  - [ ] Status line
  - [ ] Multiple main windows
  - [ ] Search forward/backward
  - [ ] Month/week/year alternate views
  - [ ] Keyboard shortcuts
  - [ ] User guide
  - [ ] About
- [ ] CLI
  - [ ] Text listings
  - [ ] Popup listings
  - [ ] New window from CLI
- [ ] Events
  - [ ] Day event window
  - [ ] Scrolling
  - [ ] Create/edit/delete items
  - [ ] Inline editing
  - [ ] Create by clicking day area
  - [ ] Drag move
  - [ ] Drag resize
  - [ ] Item title/description
  - [ ] Start time / end time / duration
  - [ ] All-day events
  - [ ] Multi-day events
  - [ ] Time zones
  - [ ] Location
  - [ ] Notes/long description
  - [ ] URL
  - [ ] Attachment
  - [ ] Priorities and highlight colors
- [ ] Tasks
  - [ ] Create/edit/delete tasks
  - [ ] Mark task done/not done
  - [ ] Task checkbox in list
  - [ ] Task due date/time
  - [ ] Option for task to automatically move forward
  - [ ] Done task stops moving forward
  - [ ] Task priority
  - [ ] Highlight always
  - [ ] Never highlight
  - [ ] Highlight future only
  - [ ] Month selector date indicators
  - [ ] Search
- [ ] Contacts
  - [ ] Create/edit/delete contacts
  - [ ] Email action
  - [ ] Quick and full contact views
- [ ] Preferences and customization
  - [ ] Event/day view range
  - [ ] Display AM/PM preference
  - [ ] Start week on Monday preference
  - [ ] Calendar font size preference
  - [ ] Light/dark theme support
  - [ ] Configurable command keys

### Translation (Weblate)

Translations can be done in [LXQt-Weblate](https://translate.lxqt-project.org/projects/lxqt-desktop/lxqt-organizer/).
