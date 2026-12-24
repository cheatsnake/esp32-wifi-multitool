#pragma once

// Public interface of the buttons module.
// Everything about pins, queues and tasks is an implementation detail.
// Button presses leave the module as events on the event bus.

// Configure button GPIOs, install interrupts and start the event task.
// Requires event_bus_init() to have been called first.
void buttons_init(void);
