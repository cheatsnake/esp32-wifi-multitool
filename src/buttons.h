#pragma once

// Public interface of the buttons module.
// Consumers only see this: how to start the module. Everything else
// (pins, table, task) is an implementation detail hidden in buttons.c.

// Configure button GPIOs and start the polling task.
// Call once from app_main().
void buttons_init(void);
