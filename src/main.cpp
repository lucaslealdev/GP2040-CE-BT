/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: Copyright (c) 2024 OpenStickCommunity (gp2040-ce.info)
 */

// Pi Pico includes
#include "pico/multicore.h"

// GP2040 includes
#include "gp2040.h"
#include "gp2040aux.h"

#include <cstdlib>

#if GP2040_BT_HOST
#include "hardware/irq.h"
#include "bluetooth/bt_gamepad_host.h"
#include "drivermanager.h"

// Bluetooth runs from interrupts on core1, on top of the PS4 RSA signing.
// The default 4kb scratch stack is too tight for both.
static uint32_t core1Stack[16 * 1024 / sizeof(uint32_t)];

// Both cores write to flash here (config on core0, pairing keys on core1), so
// each must be able to pause the other even from inside another interrupt.
static void initFlashLockout() {
	multicore_lockout_victim_init();
	irq_set_priority(SIO_FIFO_IRQ_NUM(get_core_num()), PICO_HIGHEST_IRQ_PRIORITY);
}
#endif

// Custom implementation of __gnu_cxx::__verbose_terminate_handler() to reduce binary size
namespace __gnu_cxx {
void __verbose_terminate_handler()
{
	abort();
}
}

static GP2040 * gp2040Core0 = nullptr;
static GP2040Aux * gp2040Core1 = nullptr;

// Launch our second core with additional modules loaded in
void core1() {
#if GP2040_BT_HOST
	initFlashLockout();
#else
	multicore_lockout_victim_init(); // block core 1
#endif

	// Create GP2040 w/ Additional Modules for Core 1	
	gp2040Core1->setup();
#if GP2040_BT_HOST
	if (!DriverManager::getInstance().isConfigMode())
		bt_gamepad_host_init(); // radio interrupts stay on core1
#endif
	gp2040Core1->run();
}

int main() {
	// Create GP2040 Main Core (core0), Core1 is dependent on Core0
	gp2040Core0 = new GP2040();
	gp2040Core1 = new GP2040Aux();

	// Create GP2040 Main Core - Setup Core0
	gp2040Core0->setup();

	// Create GP2040 Thread for Core1
#if GP2040_BT_HOST
	multicore_launch_core1_with_stack(core1, core1Stack, sizeof(core1Stack));
	initFlashLockout();
#else
	multicore_launch_core1(core1);
#endif

	// Sync Core0 and Core1
	while(gp2040Core1->ready() == false ) {
		__asm volatile ("nop\n");
	}
	gp2040Core0->run();

	return 0;
}
