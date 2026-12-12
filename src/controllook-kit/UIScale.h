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

#include <Rect.h>


//! In an application: the scale, 1 where the system has none.
static inline float
client_ui_scale()
{
	typedef float (*ui_scale_function)();
	static const ui_scale_function sFunction
		= (ui_scale_function)dlsym(RTLD_DEFAULT, "_Z8ui_scalev");
	return sFunction != NULL ? sFunction() : 1.0f;
}


/*!	In an application: how many pixels across one pixel of a 100% drawing
	is, a whole number so that lines stay sharp; 1 where there is no scale.
*/
static inline float
client_ui_unit()
{
	return std::max(1.0f, roundf(client_ui_scale()));
}


/*!	In an application: how many pixels wide the line of a frame that is
	\a index pixels in from the edge at 100% is, as Renku's own look draws
	it: each line ends where its 100% pixel ends scaled, rounded down. The
	lines of a frame n pixels wide at 100% then fill the floor(n * scale)
	pixels that BScrollView leaves for it: at 150% they are 1, 2, 1, 2...
	pixels wide, at 200% all 2. 1 where there is no scale.
*/
static inline int
client_line_width(int index)
{
	const float scale = std::max(1.0f, client_ui_scale());
	// a little slack, so that 3 * 1.25 doesn't round down to 3.74999
	return (int)(floorf((index + 1) * scale + 0.001f)
		- floorf(index * scale + 0.001f));
}


/*!	Places a 100% pixel drawing of a frame on a rectangle at the scale, each
	of its pixels a block \a unit pixels square, counted in from the edge it
	belongs to. Left(k) is where the k-th column in from the left starts and
	LeftEnd(k) where it ends; Right(k) is where the k-th column in from the
	right ends and RightStart(k) where it starts; the same for rows. A 100%
	FillRect(BRect(r.left + 1, r.top, r.right - 2, r.top)) becomes
	FillRect(BRect(g.Left(1), g.Top(0), g.Right(2), g.TopEnd(0))). With a
	unit of 1 each gives the 100% coordinate.
*/
class PixelGrid {
public:
	PixelGrid(const BRect& rect, float unit)
		:
		fRect(rect),
		fUnit(unit)
	{
	}

	float Unit() const { return fUnit; }

	float Left(float k) const { return fRect.left + k * fUnit; }
	float LeftEnd(float k) const { return Left(k) + fUnit - 1; }
	float Right(float k) const { return fRect.right - k * fUnit; }
	float RightStart(float k) const { return Right(k) - fUnit + 1; }

	float Top(float k) const { return fRect.top + k * fUnit; }
	float TopEnd(float k) const { return Top(k) + fUnit - 1; }
	float Bottom(float k) const { return fRect.bottom - k * fUnit; }
	float BottomStart(float k) const { return Bottom(k) - fUnit + 1; }

private:
	BRect	fRect;
	float	fUnit;
};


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
