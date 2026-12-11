/*
 * Copyright 2026, Ian Dumych, idumych@gmail.com.
 * SPDX-License-Identifier: MIT
 *
 * Renku's user interface scale (Appearance, Fonts: "Scale"), looked up at run
 * time so that one build also runs where there is none (Haiku, V\OS). There
 * the system fonts are kept multiplied by it, and saved divided by it.
 */
#ifndef UI_SCALE_H
#define UI_SCALE_H


#include <dlfcn.h>
#include <math.h>
#include <stddef.h>

#include <algorithm>


//! In an application: the scale, 1 where the system has none.
static inline float
client_ui_scale()
{
	typedef float (*ui_scale_function)();
	static const ui_scale_function sFunction
		= (ui_scale_function)dlsym(RTLD_DEFAULT, "_Z8ui_scalev");
	return sFunction != NULL ? sFunction() : 1.0f;
}


/*!	In an application: how far a default button reaches out past the others
	on each side, 3 pixels at 100%. BButton::MakeDefault() grows a button
	without a layout by this, and Renku's frame insets give it to one with a
	layout.
*/
static inline float
client_default_button_growth()
{
	return std::max(1.0f, roundf(3 * client_ui_scale()));
}


//! In a decorator (inside app_server): the scale, 0 where the system has none.
static inline float
decorator_ui_scale()
{
	static const float* sScale = (const float*)dlsym(RTLD_DEFAULT, "gUIScale");
	return sScale != NULL ? *sScale : 0.0f;
}


#endif	// UI_SCALE_H
