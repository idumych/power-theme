/*
 * Copyright 2026, Ian Dumych, idumych@gmail.com.
 * SPDX-License-Identifier: MIT
 *
 * A menu field's frame at the user interface scale. BMenuField draws the
 * frame around its menu bar, which it places a margin inside it (2 pixels,
 * kVMargin, which Renku scales down to whole pixels), so the bar covers
 * whatever a thicker frame draws further in.
 * The bar's background can draw the frame again, to show its inner part.
 */
#ifndef MENU_FIELD_FRAME_H
#define MENU_FIELD_FRAME_H


#include <ControlLook.h>
#include <MenuField.h>
#include <Window.h>

#include "UIScale.h"


/*!	In DrawMenuFieldBackground() for a menu field's menu bar, \a bar, with
	its \a rect and \a flags: true when the field's frame reaches into the
	bar at this scale, with \a frame set to the frame's whole rectangle in
	the bar's coordinates, \a background to the field's colour around it and
	\a frameFlags to the flags the field draws it with. Drawn there, the
	frame shows its part under the bar; the bar's own view clips the rest.
	False at 100% or when \a bar isn't in a menu field.
*/
static inline bool
menu_field_frame_in_bar(BView* bar, const BRect& rect, uint32 flags,
	BRect& frame, rgb_color& background, uint32& frameFlags)
{
	if (client_ui_unit() <= 1)
		return false;

	BMenuField* field = dynamic_cast<BMenuField*>(bar->Parent());
	if (field == NULL)
		return false;

	// BMenuField's margin round the bar: kVMargin, or scaled where the
	// system scales it; the bar sits that far down in the field
	const float margin = bar->Frame().top;
	frame = rect.InsetByCopy(-margin, -margin);
	background = field->LowColor();
	frameFlags = flags & BControlLook::B_DISABLED;
	if (field->IsFocus() && field->Window() != NULL
		&& field->Window()->IsActive()) {
		frameFlags |= BControlLook::B_FOCUSED;
	}
	return true;
}


#endif	// MENU_FIELD_FRAME_H
