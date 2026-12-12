/*
 * Copyright 2026, Gonx contributors.
 * Distributed under the terms of the MIT License.
 *
 * Window decorator after the "Gonx" BeOS concept artwork. See
 * GonxDecorator.h for what it looks like.
 *
 * Unlike the stock decorators this one derives from Decorator rather than
 * TabDecorator: TabDecorator keeps re-running its private (non-virtual)
 * button layout on resize, focus changes and tab drags, which would put the
 * buttons back at the tab's ends. Here every change goes through _DoLayout().
 *
 * Shapes are drawn row by row with solid colours and the footprint is built
 * from the same rows, so the rounded corners are exact to the pixel without
 * relying on anti-aliasing against whatever is behind the window.
 */


#include "GonxDecorator.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <stdio.h>

#include <Rect.h>
#include <View.h>

#include <WindowPrivate.h>

#include "DesktopSettings.h"
#include "DrawingEngine.h"
#include "DrawState.h"
#include "PatternHandler.h"
#include "UIScale.h"


//#define DEBUG_DECORATOR
#ifdef DEBUG_DECORATOR
#	define STRACE(x) printf x
#else
#	define STRACE(x) ;
#endif


static const rgb_color kFrameColor = { 158, 178, 202, 255 };
static const rgb_color kInactiveFrameColor = { 166, 183, 204, 255 };
static const rgb_color kOutlineColor = { 79, 91, 107, 255 };

// The frame is lit from the top left, as in the concept's screenshots (and
// in Dano's frame, which shares its shape): a mid-blue outline and a light
// line along the top and left, a near-black outline with a second dark line
// along the right and bottom, and a dark line round the content.
static const rgb_color kFrameOutlineLight = { 95, 120, 150, 255 };
static const rgb_color kFrameOutlineDark = { 14, 26, 42, 255 };
static const rgb_color kFrameEdgeDark = { 92, 112, 136, 255 };
static const rgb_color kFrameInnerDark = { 91, 102, 124, 255 };
static const rgb_color kResizeHighlightColor = { 64, 96, 255, 255 };
static const rgb_color kWhite = { 255, 255, 255, 255 };
static const rgb_color kBlack = { 0, 0, 0, 255 };
static const rgb_color kGlyphShadowColor = { 52, 59, 68, 255 };

static const float kResizeKnobSize = 18.0;
static const float kBorderResizeLength = 22.0;


static rgb_color
mix(rgb_color a, rgb_color b, float amount)
{
	rgb_color result;
	result.red = (uint8)roundf(a.red + (b.red - a.red) * amount);
	result.green = (uint8)roundf(a.green + (b.green - a.green) * amount);
	result.blue = (uint8)roundf(a.blue + (b.blue - a.blue) * amount);
	result.alpha = 255;
	return result;
}


/*!	How far row \a row (0 = top) of a corner with radius \a radius is pushed
	in from the straight edge.
*/
static float
corner_inset(float radius, int32 row)
{
	if (row >= radius)
		return 0;

	float distance = radius - row - 0.5f;
	return floorf(radius
		- sqrtf(std::max(radius * radius - distance * distance, 0.0f)) + 0.5f);
}


/*!	How many pixels across each pixel of the frame's 100% drawing is: Renku's
	user interface scale, rounded to a whole number so that it stays sharp;
	1 where there is no scale.
*/
static float
pixel_unit()
{
	const float scale = decorator_ui_scale();
	return scale > 0 ? std::max(1.0f, roundf(scale)) : 1.0f;
}


// The content's corners, relative to the corner of the dark line round it:
// 'B' the frame's body, 'D' the dark line.
static const char* const kInnerCorner[] = {
	"BBBD",
	"BBD.",
	"BD..",
	"D..."
};


/*!	Where pixel (\a x, \a y) of kInnerCorner lies, as a block \a unit pixels
	square, at the corner of \a frame (the content) that \a right and
	\a bottom name.
*/
static BRect
inner_corner_block(const BRect& frame, float unit, bool right, bool bottom,
	int32 x, int32 y)
{
	const float left = right ? frame.right + unit - (x + 1) * unit + 1
		: frame.left - unit + x * unit;
	const float top = bottom ? frame.bottom + unit - (y + 1) * unit + 1
		: frame.top - unit + y * unit;
	return BRect(left, top, left + unit - 1, top + unit - 1);
}


static void
offset_rect(BRect& rect, BPoint offset)
{
	if (rect.IsValid())
		rect.OffsetBy(offset);
}


//	#pragma mark - GonxDecorAddOn


GonxDecorAddOn::GonxDecorAddOn(image_id id, const char* name)
	:
	DecorAddOn(id, name)
{
}


Decorator*
GonxDecorAddOn::_AllocateDecorator(DesktopSettings& settings, BRect rect,
	Desktop* desktop)
{
	return new (std::nothrow) GonxDecorator(settings, rect, desktop);
}


//	#pragma mark - GonxDecorator


GonxDecorator::GonxDecorator(DesktopSettings& settings, BRect rect,
	Desktop* desktop)
	:
	Decorator(settings, rect, desktop),
	fFrameColor(kFrameColor),
	fInactiveFrameColor(kInactiveFrameColor),
	fOutlineColor(kOutlineColor)
{
	STRACE(("GonxDecorator: frame (%.1f,%.1f,%.1f,%.1f)\n",
		rect.left, rect.top, rect.right, rect.bottom));
	UpdateColors(settings);
}


GonxDecorator::~GonxDecorator()
{
}


void
GonxDecorator::Draw(BRect updateRect)
{
	fDrawingEngine->SetDrawState(&fDrawState);

	_DrawFrame(updateRect & fBorderRect);

	if (IsOutlineResizing())
		_DrawOutlineFrame(updateRect & fOutlineBorderRect);

	_DrawTabs(updateRect & fTitleBarRect);
	_DrawFlap(updateRect);
}


void
GonxDecorator::Draw()
{
	fDrawingEngine->SetDrawState(&fDrawState);

	_DrawFrame(fBorderRect);

	if (IsOutlineResizing())
		_DrawOutlineFrame(fOutlineBorderRect);

	_DrawTabs(fTitleBarRect);
	_DrawFlap(fBorderRect | _FlapRect(_Geometry()));
}


Decorator::Region
GonxDecorator::RegionAt(BPoint where, int32& tabIndex) const
{
	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		if (fTabList.ItemAt(i)->minimizeRect.Contains(where)) {
			tabIndex = i;
			return REGION_MINIMIZE_BUTTON;
		}
	}

	// close, zoom and the tab itself
	Region region = Decorator::RegionAt(where, tabIndex);
	if (region != REGION_NONE)
		return region;

	if (_FlapRect(_Geometry()).Contains(where)) {
		tabIndex = 0;
		return REGION_TAB;
	}

	if (fTopTab->look == B_DOCUMENT_WINDOW_LOOK && fResizeRect.Contains(where))
		return REGION_RIGHT_BOTTOM_CORNER;

	if (fLeftBorder.Contains(where))
		return REGION_LEFT_BORDER;
	if (fTopBorder.Contains(where))
		return REGION_TOP_BORDER;

	if (fRightBorder.Contains(where))
		region = REGION_RIGHT_BORDER;
	else if (fBottomBorder.Contains(where))
		region = REGION_BOTTOM_BORDER;
	else
		return REGION_NONE;

	if ((fTopTab->flags & B_NOT_RESIZABLE) == 0
		&& (fTopTab->look == B_TITLED_WINDOW_LOOK
			|| fTopTab->look == B_FLOATING_WINDOW_LOOK
			|| fTopTab->look == B_MODAL_WINDOW_LOOK
			|| fTopTab->look == kLeftTitledWindowLook)) {
		const float length = _Geometry().borderResizeLength;
		BRect resizeRect(BPoint(fBottomBorder.right - length,
			fBottomBorder.bottom - length), fBottomBorder.RightBottom());
		if (resizeRect.Contains(where))
			return REGION_RIGHT_BOTTOM_CORNER;
	}

	return region;
}


void
GonxDecorator::UpdateColors(DesktopSettings& settings)
{
	// The frame keeps the Gonx blue-grey whatever the colour scheme; the tab
	// follows the window tab colours, whose defaults (yellow when active,
	// light grey when not) already match the concept.
	fFocusTabColor = settings.UIColor(B_WINDOW_TAB_COLOR);
	fFocusTextColor = settings.UIColor(B_WINDOW_TEXT_COLOR);
	fNonFocusTabColor = settings.UIColor(B_WINDOW_INACTIVE_TAB_COLOR);
	fNonFocusTextColor = settings.UIColor(B_WINDOW_INACTIVE_TEXT_COLOR);
}


//	#pragma mark - Protected methods


Decorator::Tab*
GonxDecorator::_AllocateNewTab()
{
	Tab* tab = new (std::nothrow) Tab;
	if (tab == NULL)
		return NULL;

	tab->titleRect.Set(0, 0, -1, -1);
	tab->shelfRect.Set(0, 0, -1, -1);
	tab->slope = 0;

	_SetFocus(tab);
	return tab;
}


void
GonxDecorator::_DoLayout()
{
	const Geometry geometry = _Geometry();

	float topBand = 0;
	switch ((int)fTopTab->look) {
		case B_TITLED_WINDOW_LOOK:
		case B_DOCUMENT_WINDOW_LOOK:
		case B_FLOATING_WINDOW_LOOK:
		case kLeftTitledWindowLook:
			fBorderWidth = (int32)geometry.sideBorder;
			topBand = geometry.topBand;
			break;

		case B_MODAL_WINDOW_LOOK:
			fBorderWidth = (int32)geometry.sideBorder;
			topBand = fBorderWidth;
			break;

		case B_BORDERED_WINDOW_LOOK:
			fBorderWidth = (int32)geometry.unit;
			topBand = fBorderWidth;
			break;

		default:
			fBorderWidth = 0;
			break;
	}

	if (fBorderWidth > 0) {
		// no overlapping: the left and right borders don't include corners
		fLeftBorder.Set(fFrame.left - fBorderWidth, fFrame.top,
			fFrame.left - 1, fFrame.bottom);
		fRightBorder.Set(fFrame.right + 1, fFrame.top,
			fFrame.right + fBorderWidth, fFrame.bottom);
		fTopBorder.Set(fFrame.left - fBorderWidth, fFrame.top - topBand,
			fFrame.right + fBorderWidth, fFrame.top - 1);
		fBottomBorder.Set(fFrame.left - fBorderWidth, fFrame.bottom + 1,
			fFrame.right + fBorderWidth, fFrame.bottom + fBorderWidth);
	} else {
		fLeftBorder.Set(0, 0, -1, -1);
		fRightBorder.Set(0, 0, -1, -1);
		fTopBorder.Set(0, 0, -1, -1);
		fBottomBorder.Set(0, 0, -1, -1);
	}

	fBorderRect = BRect(fTopBorder.LeftTop(), fBottomBorder.RightBottom());

	if (fBorderWidth > geometry.unit) {
		const float knob = geometry.resizeKnob;
		fResizeRect.Set(fBottomBorder.right - knob,
			fBottomBorder.bottom - knob, fBottomBorder.right,
			fBottomBorder.bottom);
	} else
		fResizeRect.Set(0, 0, -1, -1);

	if (_HasTab()) {
		_LayoutTabs(geometry);
		return;
	}

	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		Tab* tab = static_cast<Tab*>(fTabList.ItemAt(i));
		tab->tabRect.Set(0, 0, -1, -1);
		tab->titleRect.Set(0, 0, -1, -1);
		tab->shelfRect.Set(0, 0, -1, -1);
		tab->closeRect.Set(0, 0, -1, -1);
		tab->zoomRect.Set(0, 0, -1, -1);
		tab->minimizeRect.Set(0, 0, -1, -1);
	}
	fTitleBarRect.Set(0, 0, -1, -1);
}


void
GonxDecorator::_DoOutlineLayout()
{
	fOutlineBorderWidth = 1;

	fLeftOutlineBorder.Set(fFrame.left - fOutlineBorderWidth, fFrame.top,
		fFrame.left - 1, fFrame.bottom);
	fRightOutlineBorder.Set(fFrame.right + 1, fFrame.top,
		fFrame.right + fOutlineBorderWidth, fFrame.bottom);
	fTopOutlineBorder.Set(fFrame.left - fOutlineBorderWidth,
		fFrame.top - fOutlineBorderWidth, fFrame.right + fOutlineBorderWidth,
		fFrame.top - 1);
	fBottomOutlineBorder.Set(fFrame.left - fOutlineBorderWidth,
		fFrame.bottom + 1, fFrame.right + fOutlineBorderWidth,
		fFrame.bottom + fOutlineBorderWidth);

	fOutlineBorderRect = BRect(fTopOutlineBorder.LeftTop(),
		fBottomOutlineBorder.RightBottom());
}


void
GonxDecorator::_DrawFrame(BRect rect)
{
	if (fTopTab->look == B_NO_BORDER_WINDOW_LOOK || fBorderWidth <= 0
		|| !rect.IsValid())
		return;

	if (fTopTab->look == B_BORDERED_WINDOW_LOOK) {
		BRect outline(fBorderRect);
		for (int32 i = 0; i < fBorderWidth; i++) {
			fDrawingEngine->StrokeRect(outline, fOutlineColor);
			outline.InsetBy(1, 1);
		}
		return;
	}

	const Geometry geometry = _Geometry();
	const BRect& r = fBorderRect;
	const BRect& c = fFrame;
	// each pixel of the 100% drawing a block u pixels square; the border
	// counted in them
	const float u = geometry.unit;
	const PixelGrid g(r, u);
	const int32 border = (int32)(fBorderWidth / u);

	const rgb_color base = _FrameColor(REGION_TOP_BORDER);
	const rgb_color highlight = mix(base, kWhite, 0.4f);
	const rgb_color shade = mix(base, kFrameInnerDark, 0.25f);

	// body first, then the lines over it
	fDrawingEngine->FillRect(fTopBorder, base);
	fDrawingEngine->FillRect(fLeftBorder, _FrameColor(REGION_LEFT_BORDER));
	fDrawingEngine->FillRect(fRightBorder, _FrameColor(REGION_RIGHT_BORDER));
	fDrawingEngine->FillRect(fBottomBorder,
		_FrameColor(REGION_BOTTOM_BORDER));

	// outer edges: light top and left, dark right and bottom
	fDrawingEngine->FillRect(BRect(r.left, r.top, r.right, g.TopEnd(0)),
		kFrameOutlineLight);
	fDrawingEngine->FillRect(BRect(r.left, r.top, g.LeftEnd(0), r.bottom),
		kFrameOutlineLight);
	fDrawingEngine->FillRect(BRect(g.RightStart(0), g.Top(1), r.right,
		r.bottom), kFrameOutlineDark);
	fDrawingEngine->FillRect(BRect(g.Left(1), g.BottomStart(0), r.right,
		r.bottom), kFrameOutlineDark);

	// the lines just inside them
	if (border > 2) {
		fDrawingEngine->FillRect(BRect(g.Left(1), g.Top(1), g.Right(2),
			g.TopEnd(1)), highlight);
		fDrawingEngine->FillRect(BRect(g.Left(1), g.Top(1), g.LeftEnd(1),
			g.Bottom(2)), highlight);
	}
	if (border > 3) {
		fDrawingEngine->FillRect(BRect(g.RightStart(1), g.Top(1), g.Right(1),
			g.Bottom(1)), kFrameEdgeDark);
		fDrawingEngine->FillRect(BRect(g.Left(1), g.BottomStart(1),
			g.Right(1), g.Bottom(1)), kFrameEdgeDark);
	}

	// round the content: a shading line, then the dark line next to it
	if (border > 3) {
		fDrawingEngine->FillRect(BRect(c.left - 2 * u, c.top - 2 * u,
			c.right + 2 * u, c.top - u - 1), shade);
		fDrawingEngine->FillRect(BRect(c.left - 2 * u, c.bottom + u + 1,
			c.right + 2 * u, c.bottom + 2 * u), shade);
	}
	fDrawingEngine->FillRect(BRect(c.left - u, c.top - u, c.right + u,
		c.top - 1), kFrameInnerDark);
	fDrawingEngine->FillRect(BRect(c.left - u, c.bottom + 1, c.right + u,
		c.bottom + u), kFrameInnerDark);
	fDrawingEngine->FillRect(BRect(c.left - u, c.top, c.left - 1, c.bottom),
		kFrameInnerDark);
	fDrawingEngine->FillRect(BRect(c.right + 1, c.top, c.right + u,
		c.bottom), kFrameInnerDark);

	_DrawInnerCorners(base);
	_DrawCornerOutlines(geometry.frameRadius, highlight);

	if ((fTopTab->flags & B_NOT_RESIZABLE) == 0) {
		if (fTopTab->look == B_DOCUMENT_WINDOW_LOOK) {
			if (rect.Intersects(fResizeRect))
				_DrawResizeKnob(_FrameColor(REGION_RIGHT_BOTTOM_CORNER));
		} else
			_DrawResizeGrip(geometry, highlight);
	}
}


void
GonxDecorator::_DrawOutlineFrame(BRect rect)
{
	drawing_mode oldMode;

	fDrawingEngine->SetDrawingMode(B_OP_ALPHA, oldMode);
	fDrawingEngine->SetPattern(B_MIXED_COLORS);
	fDrawingEngine->StrokeRect(rect);

	fDrawingEngine->SetDrawingMode(oldMode);
}


/*!	The tab after Dano's: a rounded tab sitting on the content's top edge,
	whose left end turns down the window's side as a flap (the first tab
	only), with a hatched grip along its left edge. A vertical gradient runs
	from the top of the tab to the bottom of the flap.
*/
void
GonxDecorator::_DrawTab(Decorator::Tab* _tab, BRect invalid)
{
	Tab* tab = static_cast<Tab*>(_tab);
	const bool first = tab == fTabList.ItemAt(0);
	if (!tab->tabRect.IsValid() || !invalid.Intersects(tab->tabRect)) {
		if (first)
			_DrawFlap(invalid);
		return;
	}

	const Geometry geometry = _Geometry();
	const bool focus = tab->isFocused;
	const float u = geometry.unit;

	if (tab->shelfRect.IsValid()) {
		const rgb_color base = _FrameColor(REGION_TOP_BORDER);
		_DrawShelf(tab, base, fOutlineColor, mix(base, kWhite, 0.35f));
	}

	const rgb_color tabColor = focus ? fFocusTabColor : fNonFocusTabColor;
	const rgb_color outline = _TabOutline(tab);
	const BRect& title = tab->titleRect;
	// the left end is Dano's; the right end is the concept's, rounded at
	// the top and curving into the band at the bottom
	_FillTopRounded(title, geometry.tabRadius, geometry.tabRightRadius,
		_TabColorAt(tab, title.top), _TabColorAt(tab, title.bottom), outline,
		mix(tabColor, kWhite, 0.6f), geometry.tabFootRadius);

	// the tab's foot is the content's top edge; on the first tab the left
	// end carries on down as the flap
	const BRect flap = first ? _FlapRect(geometry) : BRect(0, 0, -1, -1);
	const PixelGrid g(title, u);
	fDrawingEngine->FillRect(BRect(
		flap.IsValid() ? flap.right + 1 : title.left, g.BottomStart(0),
		g.Right(corner_inset(geometry.tabFootRadius / u, 0) + 1),
		title.bottom), outline);

	_DrawHatch(tab, BRect(g.Left(2), g.Top(3),
		g.LeftEnd(geometry.flapWidth / u - 2), g.Bottom(1)));

	if (flap.IsValid())
		_DrawFlap(flap);

	_DrawTitle(tab, title);
	_DrawButtons(tab, invalid);
}


void
GonxDecorator::_DrawTitle(Decorator::Tab* _tab, BRect rect)
{
	Tab* tab = static_cast<Tab*>(_tab);
	const BRect& title = tab->titleRect;

	fDrawingEngine->SetDrawingMode(B_OP_OVER);
	fDrawingEngine->SetHighColor(tab->isFocused
		? fFocusTextColor : fNonFocusTextColor);
	fDrawingEngine->SetFont(fDrawState.Font());

	font_height fontHeight;
	fDrawState.Font().GetHeight(fontHeight);

	BPoint position;
	position.x = title.left + tab->textOffset;
	position.y = floorf(((title.top + 2.0f * pixel_unit()) + title.bottom
		+ fontHeight.ascent + fontHeight.descent) / 2.0f
		- fontHeight.descent + 0.5f);

	fDrawingEngine->DrawString(tab->truncatedTitle, tab->truncatedTitleLength,
		position);

	fDrawingEngine->SetDrawingMode(B_OP_COPY);
}


void
GonxDecorator::_DrawButtons(Decorator::Tab* tab, const BRect& invalid)
{
	if (invalid.Intersects(tab->closeRect))
		_DrawClose(tab, false, tab->closeRect);
	if (invalid.Intersects(tab->zoomRect))
		_DrawZoom(tab, false, tab->zoomRect);
	if (invalid.Intersects(tab->minimizeRect))
		_DrawMinimize(tab, false, tab->minimizeRect);
}


// Button glyphs from Momo's IceWM "Gonx" theme (store.kde.org/p/1119093,
// 2004): 'W' white, 'S' its shadow, 'B' the pressed glyph, which drops one
// pixel down and right and loses its shadow. Floating windows' buttons are
// too small for them, and get 8 x 8 versions drawn the same way.

void
GonxDecorator::_DrawClose(Decorator::Tab* tab, bool direct, BRect rect)
{
	static const char* const kClose[] = {
		"WWW...WWW.",
		"WWWW.WWWWS",
		"WWWWWWWWWS",
		".WWWWWWWSS",
		"..WWWWWSS.",
		".WWWWWWW..",
		"WWWWWWWWW.",
		"WWWWSWWWWS",
		"WWWSS.WWWS",
		".SSS...SSS"
	};
	static const char* const kClosePressed[] = {
		"BBB...BBB.",
		"BBBB.BBBB.",
		"BBBBBBBBB.",
		".BBBBBBB..",
		"..BBBBB...",
		".BBBBBBB..",
		"BBBBBBBBB.",
		"BBBB.BBBB.",
		"BBB...BBB.",
		".........."
	};
	static const char* const kSmallClose[] = {
		"WW...WW.",
		"WWW.WWWS",
		".WWWWWSS",
		"..WWWSS.",
		".WWWWW..",
		"WWWSWWW.",
		"WWSS.WWS",
		".SS...SS"
	};
	static const char* const kSmallClosePressed[] = {
		"........",
		".BB...BB",
		".BBB.BBB",
		"..BBBBB.",
		"...BBB..",
		"..BBBBB.",
		".BBB.BBB",
		".BB...BB"
	};
	_DrawGlyph(rect, tab->closePressed ? kClosePressed : kClose,
		tab->closePressed ? kSmallClosePressed : kSmallClose, direct);
}


void
GonxDecorator::_DrawZoom(Decorator::Tab* tab, bool direct, BRect rect)
{
	static const char* const kZoom[] = {
		"WWWW.WWWW.",
		"WWSSS.SWWS",
		"WSS.....WS",
		"WS......WS",
		".S..W....S",
		"W....S..W.",
		"WS......WS",
		"WW.....WWS",
		"WWWW.WWWWS",
		".SSSS.SSSS"
	};
	static const char* const kZoomPressed[] = {
		"..........",
		".BBBB.BBBB",
		".BB.....BB",
		".B.......B",
		".B.......B",
		".....B....",
		".B.......B",
		".B.......B",
		".BB.....BB",
		".BBBB.BBBB"
	};
	static const char* const kSmallZoom[] = {
		"WWW.WWW.",
		"WWSS.WWS",
		"WSS...WS",
		".S.W...S",
		"W...S.W.",
		"WW...WWS",
		"WWW.WWWS",
		".SSS.SSS"
	};
	static const char* const kSmallZoomPressed[] = {
		"........",
		".BBB.BBB",
		".BB...BB",
		".B.....B",
		"....B...",
		".B.....B",
		".BB...BB",
		".BBB.BBB"
	};
	_DrawGlyph(rect, tab->zoomPressed ? kZoomPressed : kZoom,
		tab->zoomPressed ? kSmallZoomPressed : kSmallZoom, direct);
}


void
GonxDecorator::_DrawMinimize(Decorator::Tab* tab, bool direct, BRect rect)
{
	static const char* const kMinimize[] = {
		"WWWW......",
		"WWWWS.....",
		"WWWWS.....",
		"WWWWSWWWW.",
		".SSSSWWWWS",
		"...WWWWWWS",
		"...WWWWWWS",
		"...WWWWWWS",
		"...WWWWWWS",
		"....SSSSSS"
	};
	static const char* const kMinimizePressed[] = {
		"..........",
		".BBBB.....",
		".BBBB.....",
		".BBBB.....",
		".BBBBBBBBB",
		"....BBBBBB",
		"....BBBBBB",
		"....BBBBBB",
		"....BBBBBB",
		"....BBBBBB"
	};
	static const char* const kSmallMinimize[] = {
		"WWW.....",
		"WWWS....",
		"WWWSWWW.",
		".SSSWWWS",
		"..WWWWWS",
		"..WWWWWS",
		"..WWWWWS",
		"...SSSSS"
	};
	static const char* const kSmallMinimizePressed[] = {
		"........",
		".BBB....",
		".BBB....",
		".BBB.BBB",
		".....BBB",
		"...BBBBB",
		"...BBBBB",
		"...BBBBB"
	};
	_DrawGlyph(rect, tab->minimizePressed ? kMinimizePressed : kMinimize,
		tab->minimizePressed ? kSmallMinimizePressed : kSmallMinimize,
		direct);
}


void
GonxDecorator::_SetTitle(Decorator::Tab* tab, const char* string,
	BRegion* updateRegion)
{
	if (updateRegion != NULL)
		updateRegion->Include(&GetFootprint());

	_DoLayout();
	_DoOutlineLayout();

	if (updateRegion == NULL)
		return;

	BRegion footprint;
	_GetFootprint(&footprint);
	updateRegion->Include(&footprint);
}


void
GonxDecorator::_SetFocus(Decorator::Tab* tab)
{
	tab->buttonFocus = IsFocus(tab)
		|| ((tab->look == B_FLOATING_WINDOW_LOOK
			|| tab->look == kLeftTitledWindowLook)
			&& (tab->flags & B_AVOID_FOCUS) != 0);
}


bool
GonxDecorator::_SetTabLocation(Decorator::Tab* _tab, float location,
	bool isShifting, BRegion* updateRegion)
{
	// Tabs of a stack sit side by side; only a lone tab slides.
	if (CountTabs() != 1 || !_HasTab())
		return false;

	Tab* tab = static_cast<Tab*>(_tab);
	const Geometry geometry = _Geometry();

	const float available = fFrame.Width() + 1 + 2 * fBorderWidth
		+ geometry.overhang;
	const float maxOffset = floorf(available - _TabsWidth(geometry));
	if (maxOffset <= 0)
		return false;

	location = std::max(0.0f, std::min(location, maxOffset));
	if ((uint32)floorf(location) == tab->tabOffset)
		return false;

	if (updateRegion != NULL) {
		updateRegion->Include(fTitleBarRect);
		updateRegion->Include(_FlapRect(geometry));
	}

	tab->tabLocation = location / maxOffset;
	_LayoutTabs(geometry);

	if (updateRegion != NULL) {
		updateRegion->Include(fTitleBarRect);
		updateRegion->Include(_FlapRect(geometry));
	}

	return true;
}


bool
GonxDecorator::_SetSettings(const BMessage& settings, BRegion* updateRegion)
{
	float location;
	bool modified = false;
	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		if (settings.FindFloat("tab location", i, &location) != B_OK)
			return false;
		modified |= _SetTabLocation(_TabAt(i), location, false, updateRegion);
	}
	return modified;
}


void
GonxDecorator::_UpdateFont(DesktopSettings& settings)
{
	// bold, as in the concept's tabs
	ServerFont font;
	if (_IsSmall())
		settings.GetDefaultPlainFont(font);
	else
		settings.GetDefaultBoldFont(font);

	font.SetFlags(B_FORCE_ANTIALIASING);
	font.SetSpacing(B_STRING_SPACING);
	fDrawState.SetFont(font);
}


void
GonxDecorator::_MoveBy(BPoint offset)
{
	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		Tab* tab = static_cast<Tab*>(fTabList.ItemAt(i));
		offset_rect(tab->tabRect, offset);
		offset_rect(tab->titleRect, offset);
		offset_rect(tab->shelfRect, offset);
		offset_rect(tab->closeRect, offset);
		offset_rect(tab->zoomRect, offset);
		offset_rect(tab->minimizeRect, offset);
	}

	fFrame.OffsetBy(offset);
	offset_rect(fTitleBarRect, offset);
	offset_rect(fResizeRect, offset);
	offset_rect(fBorderRect, offset);
	offset_rect(fLeftBorder, offset);
	offset_rect(fRightBorder, offset);
	offset_rect(fTopBorder, offset);
	offset_rect(fBottomBorder, offset);
}


void
GonxDecorator::_ResizeBy(BPoint offset, BRegion* dirty)
{
	if (dirty != NULL) {
		BRegion before;
		_GetFootprint(&before);
		dirty->Include(&before);
	}

	fFrame.right += offset.x;
	fFrame.bottom += offset.y;
	_DoLayout();

	if (dirty != NULL) {
		BRegion after;
		_GetFootprint(&after);
		dirty->Include(&after);
	}
}


bool
GonxDecorator::_AddTab(DesktopSettings& settings, int32 index,
	BRegion* updateRegion)
{
	if (updateRegion != NULL && fTitleBarRect.IsValid())
		updateRegion->Include(fTitleBarRect);

	_UpdateFont(settings);
	_DoLayout();
	_DoOutlineLayout();

	if (updateRegion != NULL)
		updateRegion->Include(fTitleBarRect);
	return true;
}


bool
GonxDecorator::_RemoveTab(int32 index, BRegion* updateRegion)
{
	if (updateRegion != NULL)
		updateRegion->Include(fTitleBarRect);

	_DoLayout();
	_DoOutlineLayout();

	if (updateRegion != NULL)
		updateRegion->Include(fTitleBarRect);
	return true;
}


bool
GonxDecorator::_MoveTab(int32 from, int32 to, bool isMoving,
	BRegion* updateRegion)
{
	if (updateRegion != NULL)
		updateRegion->Include(fTitleBarRect);

	_DoLayout();

	if (updateRegion != NULL)
		updateRegion->Include(fTitleBarRect);
	return true;
}


void
GonxDecorator::_GetFootprint(BRegion* region)
{
	if (region == NULL || fTopTab->look == B_NO_BORDER_WINDOW_LOOK
		|| fBorderWidth <= 0)
		return;

	if (fTopTab->look == B_BORDERED_WINDOW_LOOK) {
		region->Include(fTopBorder);
		region->Include(fLeftBorder);
		region->Include(fRightBorder);
		region->Include(fBottomBorder);
		return;
	}

	const Geometry geometry = _Geometry();
	const float u = geometry.unit;

	BRegion frame;
	_IncludeRounded(&frame, fBorderRect, geometry.frameRadius);
	frame.Exclude(fFrame);
	region->Include(&frame);

	// the content's rounded corners (see _DrawInnerCorners()): the pixels of
	// kInnerCorner that lie inside the content
	const bool knob = fTopTab->look == B_DOCUMENT_WINDOW_LOOK
		&& (fTopTab->flags & B_NOT_RESIZABLE) == 0;
	for (int32 corner = 0; corner < 4; corner++) {
		const bool right = corner == 1 || corner == 3;
		const bool bottom = corner >= 2;
		if (right && bottom && knob)
			continue;
		region->Include(inner_corner_block(fFrame, u, right, bottom, 1, 1));
		region->Include(inner_corner_block(fFrame, u, right, bottom, 2, 1));
		region->Include(inner_corner_block(fFrame, u, right, bottom, 1, 2));
	}

	if (knob)
		region->Include(fResizeRect);

	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		Tab* tab = static_cast<Tab*>(fTabList.ItemAt(i));
		if (!tab->titleRect.IsValid())
			continue;

		_IncludeTopRounded(region, tab->titleRect, geometry.tabRadius,
			geometry.tabRightRadius, geometry.tabFootRadius);
		_IncludeShelf(region, tab);
	}

	_IncludeFlap(region, geometry);
}


//	#pragma mark - Private methods


bool
GonxDecorator::_HasTab() const
{
	switch ((int)fTopTab->look) {
		case B_TITLED_WINDOW_LOOK:
		case B_DOCUMENT_WINDOW_LOOK:
		case B_FLOATING_WINDOW_LOOK:
		case kLeftTitledWindowLook:
			return true;
	}
	return false;
}


bool
GonxDecorator::_IsSmall() const
{
	return fTopTab != NULL && (fTopTab->look == B_FLOATING_WINDOW_LOOK
		|| fTopTab->look == kLeftTitledWindowLook);
}


GonxDecorator::Geometry
GonxDecorator::_Geometry() const
{
	// Sizes measured from the concept screenshots at a 12 pt font, then
	// scaled with the font like the stock decorators do. On Renku the frame
	// is pixel art drawn at the user interface scale: each of its pixels is
	// a block of pixel_unit() whole pixels, and its sizes are the 100% ones
	// times that.
	Geometry geometry;
	const bool small = _IsSmall();
	// Renku: the user interface scale, which the system fonts follow
	const float uiScale = decorator_ui_scale();
	const float scale = uiScale > 0 ? uiScale
		: std::max(fDrawState.Font().Size() / 12.0f, 1.0f);
	const float unit = pixel_unit();
	auto size = [&](float value) {
		return uiScale > 0 ? value * unit : roundf(value * scale);
	};

	font_height fontHeight;
	fDrawState.Font().GetHeight(fontHeight);
	const float textHeight = ceilf(fontHeight.ascent + fontHeight.descent);

	geometry.scale = scale;
	geometry.unit = unit;
	geometry.sideBorder = size(small ? 3 : 5);
	geometry.topBand = size(small ? 7 : 11);
	// The tab rises well above the band, as in Dano's; it is a whole number
	// of the drawing's pixels high.
	geometry.tabHeight = ceilf(std::max(textHeight + roundf(3 * scale),
		geometry.topBand + size(small ? 5 : 9)) / unit) * unit;
	// the tab's foot stops short of the content, leaving a strip of the
	// band (and the content's dark edge) showing under it, as in the concept
	geometry.tabGap = size(small ? 2 : 3);
	// the flap hangs entirely outside the window, beside its left border
	geometry.flapWidth = size(small ? 7 : 11);
	geometry.overhang = geometry.flapWidth;
	// The flap runs well down the window's side and ends in a 45 degree
	// cut that lands on the frame's outer edge.
	geometry.flapDepth = size(small ? 6 : 11);
	geometry.tabRadius = size(small ? 5 : 8);
	geometry.tabRightRadius = size(small ? 6 : 10);
	geometry.tabFootRadius = size(small ? 5 : 8);
	geometry.frameRadius = size(small ? 4 : 6);
	geometry.titlePadding = size(small ? 7 : 10);
	geometry.buttonSize = size(small ? 8 : 10);
	geometry.buttonGap = size(2);
	geometry.shelfMargin = size(small ? 3 : 5);
	geometry.shelfRise = size(small ? 3 : 4);
	geometry.slope = size(small ? 5 : 8);
	geometry.hatchStart = size(5);
	geometry.resizeKnob = size(kResizeKnobSize);
	geometry.gripLength = size(12);
	geometry.borderResizeLength = uiScale > 0 ? kBorderResizeLength * unit
		: kBorderResizeLength * scale;
	return geometry;
}


int32
GonxDecorator::_ButtonCount(Tab* tab) const
{
	int32 count = 0;
	if ((tab->flags & B_NOT_CLOSABLE) == 0)
		count++;
	if ((tab->flags & B_NOT_ZOOMABLE) == 0)
		count++;
	if ((tab->flags & B_NOT_MINIMIZABLE) == 0)
		count++;
	return count;
}


float
GonxDecorator::_TabsWidth(const Geometry& geometry) const
{
	float width = 0;
	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		const Tab* tab = static_cast<const Tab*>(fTabList.ItemAt(i));
		if (tab->tabRect.IsValid())
			width += tab->tabRect.Width() + 1;
	}
	return width;
}


float
GonxDecorator::_TabsOrigin(const Geometry& geometry) const
{
	return fFrame.left - fBorderWidth - geometry.overhang;
}


void
GonxDecorator::_LayoutTabs(const Geometry& geometry)
{
	const int32 count = fTabList.CountItems();
	if (count == 0) {
		fTitleBarRect.Set(0, 0, -1, -1);
		return;
	}

	const ServerFont& font = fDrawState.Font();
	const float origin = _TabsOrigin(geometry);
	const float available = fFrame.Width() + 1 + 2 * fBorderWidth
		+ geometry.overhang;

	const float tabBottom = fFrame.top - geometry.tabGap - 1;
	const float tabTop = tabBottom - geometry.tabHeight + 1;
	const float shelfTop = fTopBorder.top - geometry.shelfRise;
	// the title starts past the hatched grip at the tab's left end
	const float textOffset = geometry.flapWidth + geometry.hatchStart;
	const float minTitle = textOffset + geometry.titlePadding
		+ roundf(16 * geometry.scale);

	// what every tab would like, and what it could live with
	float wanted[count];
	float shelves[count];
	float sumWanted = 0;
	float sumShrinkable = 0;
	float sumMinimum = 0;
	for (int32 i = 0; i < count; i++) {
		Tab* tab = static_cast<Tab*>(fTabList.ItemAt(i));
		const char* title = Title(tab);
		wanted[i] = std::max(minTitle,
			ceilf(font.StringWidth(title, strlen(title)))
				+ textOffset + geometry.titlePadding);

		const int32 buttons = _ButtonCount(tab);
		shelves[i] = buttons == 0 ? 0
			: 2 * geometry.shelfMargin + buttons * geometry.buttonSize
				+ (buttons - 1) * geometry.buttonGap + geometry.slope;

		sumWanted += wanted[i] + shelves[i];
		sumShrinkable += wanted[i] - minTitle;
		sumMinimum += minTitle + shelves[i];
	}

	float shrink = 0;
	if (sumWanted > available && sumShrinkable > 0)
		shrink = std::min(1.0f, (sumWanted - available) / sumShrinkable);

	float x = origin;
	if (count == 1) {
		Tab* tab = static_cast<Tab*>(fTabList.ItemAt(0));
		const float width = wanted[0] - (wanted[0] - minTitle) * shrink
			+ shelves[0];
		const float maxOffset = std::max(0.0f, floorf(available - width));
		x += floorf(tab->tabLocation * maxOffset);
	}

	for (int32 i = 0; i < count; i++) {
		Tab* tab = static_cast<Tab*>(fTabList.ItemAt(i));
		const float titleWidth = floorf(wanted[i]
			- (wanted[i] - minTitle) * shrink);

		tab->titleRect.Set(x, tabTop, x + titleWidth - 1, tabBottom);
		tab->textOffset = textOffset;

		tab->closeRect.Set(0, 0, -1, -1);
		tab->zoomRect.Set(0, 0, -1, -1);
		tab->minimizeRect.Set(0, 0, -1, -1);

		if (shelves[i] > 0) {
			tab->shelfRect.Set(tab->titleRect.right + 1, shelfTop,
				tab->titleRect.right + shelves[i],
				fTopBorder.top + 2 * geometry.unit - 1);
			tab->slope = geometry.slope;

			// buttons in the concept's order: close, zoom, minimize
			const float size = geometry.buttonSize;
			// centred beside the tab, but clear of the shelf's top edge
			const float top = std::max(shelfTop + 2 * geometry.unit,
				floorf((shelfTop + tabBottom + 1 - size) / 2));
			float left = tab->shelfRect.left + geometry.shelfMargin;
			BRect* rects[3] = { &tab->closeRect, &tab->zoomRect,
				&tab->minimizeRect };
			const uint32 hidden[3] = { B_NOT_CLOSABLE, B_NOT_ZOOMABLE,
				B_NOT_MINIMIZABLE };
			for (int32 b = 0; b < 3; b++) {
				if ((tab->flags & hidden[b]) != 0)
					continue;
				rects[b]->Set(left, top, left + size - 1, top + size - 1);
				left += size + geometry.buttonGap;
			}
		} else {
			tab->shelfRect.Set(0, 0, -1, -1);
			tab->slope = 0;
		}

		tab->tabRect.Set(tab->titleRect.left, tabTop,
			tab->shelfRect.IsValid() ? tab->shelfRect.right
				: tab->titleRect.right, tabBottom);
		tab->tabOffset = (uint32)(tab->tabRect.left - origin);

		tab->minTabSize = 0;
		tab->maxTabSize = wanted[i] + shelves[i];

		tab->truncatedTitle = Title(tab);
		font.TruncateString(&tab->truncatedTitle,
			count > 1 ? B_TRUNCATE_END : B_TRUNCATE_MIDDLE,
			titleWidth - textOffset - geometry.titlePadding);
		tab->truncatedTitleLength = tab->truncatedTitle.Length();

		if (i == 0)
			fTitleBarRect = tab->tabRect;
		else
			fTitleBarRect = fTitleBarRect | tab->tabRect;

		x = tab->tabRect.right + 1;
	}

	// Decorator::GetSizeLimits() keeps the window at least this wide
	static_cast<Tab*>(fTabList.ItemAt(0))->minTabSize
		= sumMinimum - geometry.overhang;
}


/*!	The first tab's left end turns down the window's side as a flap,
	outside the frame's left border, to well below the top of the content.
	Only while the tab sits at the left edge.
*/
BRect
GonxDecorator::_FlapRect(const Geometry& geometry) const
{
	const Tab* tab = static_cast<const Tab*>(fTabList.ItemAt(0));
	if (tab == NULL || !tab->titleRect.IsValid() || !_HasTab()
		|| tab->titleRect.left > fLeftBorder.left - 2)
		return BRect(0, 0, -1, -1);

	// it hangs beside the frame's left border without covering it
	return BRect(tab->titleRect.left, tab->titleRect.bottom + 1,
		fLeftBorder.left - 1, fFrame.top + geometry.flapDepth);
}


/*!	The tab's colour at row \a y: a blend from light at the tab's top to
	dark at the bottom of the flap, so the flap carries on where the tab
	leaves off.
*/
rgb_color
GonxDecorator::_TabColorAt(const Tab* tab, float y) const
{
	const bool focus = tab->isFocused;
	const rgb_color tabColor = focus ? fFocusTabColor : fNonFocusTabColor;
	// the concept's yellow stays bright down the tab and only darkens to
	// gold towards the bottom of the flap
	const rgb_color light = mix(tabColor, kWhite, focus ? 0.35f : 0.45f);
	const rgb_color dark = mix(tabColor, kBlack, focus ? 0.16f : 0.1f);

	const float top = tab->titleRect.top;
	const float bottom = fFrame.top + _Geometry().flapDepth;
	const float position = bottom > top
		? std::max(0.0f, std::min(1.0f, (y - top) / (bottom - top))) : 0;
	return mix(light, dark, position);
}


rgb_color
GonxDecorator::_TabOutline(const Tab* tab) const
{
	// a dark shade of the tab's own colour, as in the concept's tabs
	return tab->isFocused ? mix(fFocusTabColor, kBlack, 0.72f)
		: mix(fNonFocusTabColor, kBlack, 0.38f);
}


/*!	Dano's grip: light diagonals every fourth pixel, each followed by a
	slightly darker one, over the tab's colour.
*/
void
GonxDecorator::_DrawHatch(const Tab* tab, BRect rect)
{
	if (!rect.IsValid())
		return;

	// in blocks of the drawing's pixels, on the grid that starts at the
	// first tab's top left corner, so the flap's carries on from the tab's
	const float u = pixel_unit();
	const Tab* first = static_cast<const Tab*>(fTabList.ItemAt(0));
	const float originX = first != NULL ? first->titleRect.left : rect.left;
	const float originY = first != NULL ? first->titleRect.top : rect.top;
	const int32 originPhase = (int32)(originX + originY);

	for (float y = rect.top; y <= rect.bottom; y += u) {
		const rgb_color color = _TabColorAt(tab, y);
		const rgb_color light = mix(color, kWhite, 0.4f);
		const rgb_color dark = mix(color, kBlack, 0.06f);
		const int32 row = (int32)floorf((y - originY) / u);
		for (float x = rect.left; x <= rect.right; x += u) {
			const int32 column = (int32)floorf((x - originX) / u);
			const int32 phase = ((column + row + originPhase) % 4 + 4) % 4;
			if (phase != 0 && phase != 2)
				continue;
			const BRect block = BRect(x, y, x + u - 1, y + u - 1) & rect;
			fDrawingEngine->FillRect(block, phase == 0 ? light : dark);
		}
	}
}


/*!	How far row \a y of the flap is cut in from its left edge: nothing down
	the first part of its length, then a rounded bottom left corner whose
	bottom edge meets the frame's outer edge at a right angle.
*/
float
GonxDecorator::_FlapInset(const BRect& flap, float y) const
{
	// a quarter circle as wide as the flap: the left edge curves round
	// until the bottom edge runs level into the frame, meeting it square;
	// in blocks of the drawing's pixels
	const float u = pixel_unit();
	const float radius = std::min(floorf((flap.Width() + 1) / u),
		floorf((flap.Height() + 1) / u));
	return corner_inset(radius, (int32)floorf((flap.bottom - y) / u)) * u;
}


/*!	The flap's rounded bottom left corner, drawn smoothly: each pixel near
	the curve mixes the outline, the flap's colour (darkening just inside the
	edge, as in the concept) and what lies outside, by how much of it each
	covers. Outside, a soft shadow falls down and to the right. With \a region
	set this only collects the pixels it would touch, for the footprint.

	The decorator can't blend with what is behind the window, so outside the
	curve the desktop colour stands in for it.
*/
void
GonxDecorator::_FlapEdge(const BRect& flap, BRegion* region) const
{
	if (!flap.IsValid())
		return;

	// Worked out in the 100% drawing's pixels, counted from the flap's left
	// top corner, each set as a block of u pixels: the flap spans
	// [0, width) x [0, height) in pixel edges.
	const float u = pixel_unit();
	const float width = floorf((flap.Width() + 1) / u);
	const float height = floorf((flap.Height() + 1) / u);
	const float left = 0;
	const float bottom = height;
	const float radius = std::min(width, height);
	const float centerX = left + radius;
	const float centerY = bottom - radius;

	// signed distance from the flap's edge (positive outside), for the part
	// of its outline that faces left and down
	auto distance = [&](float x, float y) {
		if (x < centerX && y > centerY)
			return hypotf(x - centerX, y - centerY) - radius;
		return std::max(left - x, y - bottom);
	};

	const Tab* tab = static_cast<const Tab*>(fTabList.ItemAt(0));
	const rgb_color outline = _TabOutline(tab);
	const rgb_color desktop = _DesktopColor();
	// only a hint of a shadow
	const float kShadowOffset = 1.0f;
	const float kShadowReach = 2.0f;
	const float kShadowStrength = 0.22f;

	const float lastX = std::min(width - 1 + 4,
		floorf((fLeftBorder.left - flap.left) / u) - 1);
	for (float py = floorf(centerY) - 1; py <= height - 1 + 4; py++) {
		const float rowTop = flap.top + py * u;
		for (float px = -1; px <= lastX; px++) {
			const float x = px + 0.5f;
			const float y = py + 0.5f;
			const float d = distance(x, y);

			// coverage of outside, the one pixel outline, and the inside
			const float outside = std::max(0.0f, std::min(1.0f, d + 0.5f));
			const float inside = std::max(0.0f, std::min(1.0f, -d - 0.5f));
			const float line = 1 - outside - inside;

			const float shadowDistance = std::max(0.0f,
				distance(x - kShadowOffset, y - kShadowOffset));
			const float shadow = kShadowStrength
				* std::max(0.0f, 1 - shadowDistance / kShadowReach);

			const bool rowInside = py <= height - 1
				&& px * u >= _FlapInset(flap, rowTop);
			if (outside >= 1 && shadow < 0.02f && !rowInside)
				continue;
			if (inside >= 1 && d < -2.5f)
				continue;

			const float blockLeft = flap.left + px * u;
			const BRect block(blockLeft, rowTop, blockLeft + u - 1,
				rowTop + u - 1);
			if (region != NULL) {
				region->Include(block);
				continue;
			}

			const rgb_color under = mix(desktop, kBlack, shadow);
			const rgb_color fill = mix(_TabColorAt(tab, rowTop), kBlack,
				0.3f * std::max(0.0f, std::min(1.0f, 2.5f + d)));

			rgb_color color;
			color.red = (uint8)roundf(fill.red * inside + outline.red * line
				+ under.red * outside);
			color.green = (uint8)roundf(fill.green * inside
				+ outline.green * line + under.green * outside);
			color.blue = (uint8)roundf(fill.blue * inside + outline.blue * line
				+ under.blue * outside);
			color.alpha = 255;
			fDrawingEngine->FillRect(block, color);
		}
	}
}


/*!	The colour the flap's shadow darkens, standing in for what is behind the
	window (a decorator can't blend with it): the Gonx desktop colour, which
	gonx-theme sets. Reading the actual workspace colour would mean reaching
	into app_server's Desktop internals, which change between builds.
*/
rgb_color
GonxDecorator::_DesktopColor() const
{
	static const rgb_color kGonxDesktop = { 128, 157, 189, 255 };
	return kGonxDesktop;
}


void
GonxDecorator::_IncludeFlap(BRegion* region, const Geometry& geometry) const
{
	const BRect flap = _FlapRect(geometry);
	if (!flap.IsValid())
		return;

	const float u = geometry.unit;
	for (float y = flap.top; y <= flap.bottom; y += u) {
		region->Include(BRect(flap.left + _FlapInset(flap, y), y, flap.right,
			y + u - 1));
	}

	_FlapEdge(flap, region);
}


void
GonxDecorator::_DrawFlap(BRect invalid)
{
	const Geometry geometry = _Geometry();
	const BRect flap = _FlapRect(geometry);
	const float u = geometry.unit;
	// the shadow reaches three pixels past the flap
	if (!flap.IsValid()
		|| !invalid.Intersects(BRect(flap.left, flap.top, flap.right + 3 * u,
			flap.bottom + 3 * u)))
		return;

	const Tab* tab = static_cast<const Tab*>(fTabList.ItemAt(0));
	const rgb_color outline = _TabOutline(tab);

	// row by row of the drawing's pixels, each u pixels high
	for (float y = flap.top; y <= flap.bottom; y += u) {
		const float rowBottom = y + u - 1;
		const float inset = _FlapInset(flap, y);
		const float left = flap.left + inset;

		// the bottom row closes the flap over the frame's border
		if (rowBottom >= flap.bottom) {
			fDrawingEngine->FillRect(BRect(left, y, flap.right, rowBottom),
				outline);
			continue;
		}

		const rgb_color color = _TabColorAt(tab, y);
		fDrawingEngine->FillRect(BRect(left, y, flap.right - u, rowBottom),
			color);

		// outline: the left edge and its cut, joining this row's edge to the
		// next row's, and the side facing the content
		const float below = _FlapInset(flap, y + u);
		const float edge = flap.left + std::max(inset, below - u);
			// where the outline's last block starts
		fDrawingEngine->FillRect(BRect(left, y, edge + u - 1, rowBottom),
			outline);
		fDrawingEngine->FillRect(BRect(flap.right - u + 1, y, flap.right,
			rowBottom), outline);
		if (inset == 0 && below == 0) {
			fDrawingEngine->FillRect(BRect(flap.left + u, y,
				flap.left + 2 * u - 1, rowBottom), mix(color, kWhite, 0.35f));
		} else {
			// round the curve the edge is heavier, as in the concept
			fDrawingEngine->FillRect(BRect(edge + u, y, edge + 2 * u - 1,
				rowBottom), mix(color, kBlack, 0.3f));
		}

		// the grip follows the cut down
		_DrawHatch(tab, BRect(edge + 2 * u, y, flap.right - 2 * u,
			rowBottom));
	}

	// redraw the rounded corner smoothly, with its shadow
	_FlapEdge(flap, NULL);

	// The content's top left corner is the frame's: its dark inner line
	// curves round it between the tab's foot and the flap.
	const rgb_color base = _FrameColor(REGION_LEFT_BORDER);
	for (int32 y = 0; y < 4; y++) {
		for (int32 x = 0; x < 4; x++) {
			const char pixel = kInnerCorner[y][x];
			if (pixel == '.')
				continue;
			fDrawingEngine->FillRect(
				inner_corner_block(fFrame, u, false, false, x, y),
				pixel == 'D' ? kFrameInnerDark : base);
		}
	}
}


void
GonxDecorator::_IncludeRounded(BRegion* region, BRect rect,
	float radius) const
{
	if (!rect.IsValid())
		return;

	// in blocks of the drawing's pixels, as _DrawCornerOutlines() draws it
	const float u = pixel_unit();
	const float blocks = radius / u;
	const int32 rows = (int32)std::min(blocks,
		floorf((rect.Height() + 1) / u / 2));
	for (int32 row = 0; row < rows; row++) {
		const float inset = corner_inset(blocks, row) * u;
		region->Include(BRect(rect.left + inset, rect.top + row * u,
			rect.right - inset, rect.top + row * u + u - 1));
		region->Include(BRect(rect.left + inset, rect.bottom - row * u - u + 1,
			rect.right - inset, rect.bottom - row * u));
	}
	if (rect.top + rows * u <= rect.bottom - rows * u) {
		region->Include(BRect(rect.left, rect.top + rows * u, rect.right,
			rect.bottom - rows * u));
	}
}


/*!	Outlines the four rounded outer corners of the frame, light at the top
	left, dark at the bottom right. Each row's outline runs from its own edge
	to the edge of the row nearer the middle, and the pixel inside it takes
	the line that runs beside the outline on that side.
*/
void
GonxDecorator::_DrawCornerOutlines(float radius, rgb_color highlight)
{
	// in blocks of the drawing's pixels
	const float u = pixel_unit();
	const BRect& r = fBorderRect;
	const PixelGrid g(r, u);
	const float blocks = radius / u;
	const int32 rows = (int32)std::min(blocks, floorf((r.Height() + 1) / u / 2));
	const float half = rows / 2.0f;

	for (int32 row = 0; row < rows; row++) {
		const float inset = corner_inset(blocks, row);
		const float previous = row == 0 ? inset + 1
			: corner_inset(blocks, row - 1);
		const float end = std::max(inset, previous - 1);

		for (int32 i = 0; i < 2; i++) {
			const bool top = i == 0;
			const float y = top ? g.Top(row) : g.BottomStart(row);
			const float yEnd = y + u - 1;

			// near the top edge the top's colours win, near the sides theirs
			const rgb_color leftOutline = top || row >= half
				? kFrameOutlineLight : kFrameOutlineDark;
			const rgb_color rightOutline = top && row < half
				? kFrameOutlineLight : kFrameOutlineDark;
			const rgb_color leftInner = top || row >= half
				? highlight : kFrameEdgeDark;
			const rgb_color rightInner = top && row < half
				? highlight : kFrameEdgeDark;

			fDrawingEngine->FillRect(BRect(g.Left(inset), y, g.LeftEnd(end),
				yEnd), leftOutline);
			fDrawingEngine->FillRect(BRect(g.RightStart(end), y,
				g.Right(inset), yEnd), rightOutline);
			if (row > 0) {
				fDrawingEngine->FillRect(BRect(g.Left(end + 1), y,
					g.LeftEnd(end + 1), yEnd), leftInner);
				fDrawingEngine->FillRect(BRect(g.RightStart(end + 1), y,
					g.Right(end + 1), yEnd), rightInner);
			}
		}
	}
}


/*!	The content's corners are rounded too: the frame takes a few of their
	pixels (see _GetFootprint()) and the dark line round the content follows
	the curve. A document window's resize knob already fills its corner.
*/
void
GonxDecorator::_DrawInnerCorners(rgb_color base)
{
	const float u = pixel_unit();
	const bool knob = fTopTab->look == B_DOCUMENT_WINDOW_LOOK
		&& (fTopTab->flags & B_NOT_RESIZABLE) == 0;

	for (int32 corner = 0; corner < 4; corner++) {
		const bool right = corner == 1 || corner == 3;
		const bool bottom = corner >= 2;
		if (right && bottom && knob)
			continue;

		for (int32 y = 0; y < 4; y++) {
			for (int32 x = 0; x < 4; x++) {
				const char pixel = kInnerCorner[y][x];
				if (pixel == '.')
					continue;
				fDrawingEngine->FillRect(
					inner_corner_block(fFrame, u, right, bottom, x, y),
					pixel == 'D' ? kFrameInnerDark : base);
			}
		}
	}
}


/*!	A two-tone bracket inside the bottom right corner marks where the window
	is resized, like Dano's frame.
*/
void
GonxDecorator::_DrawResizeGrip(const Geometry& geometry, rgb_color highlight)
{
	// counted in the drawing's pixels from the frame's bottom right corner
	const float u = geometry.unit;
	if (fBorderWidth / u < 4)
		return;

	const float length = geometry.gripLength / u;
	const PixelGrid g(fBorderRect, u);
	const rgb_color dark = kFrameEdgeDark;

	// a column \a k in from the right, from row \a from up from the bottom
	// down to row \a to; and the same for a row
	auto column = [&](float k, float from, float to, rgb_color color) {
		fDrawingEngine->FillRect(BRect(g.RightStart(k), g.BottomStart(from),
			g.Right(k), g.Bottom(to)), color);
	};
	auto row = [&](float k, float from, float to, rgb_color color) {
		fDrawingEngine->FillRect(BRect(g.RightStart(from), g.BottomStart(k),
			g.Right(to), g.Bottom(k)), color);
	};

	// down the right side, round the corner, along the bottom
	column(3, length, 5, dark);
	column(2, length, 4, highlight);
	column(4, 4, 4, dark);
	column(3, 3, 3, highlight);
	row(3, length, 5, dark);
	row(2, length, 4, highlight);
}


void
GonxDecorator::_IncludeTopRounded(BRegion* region, BRect rect,
	float leftRadius, float rightRadius, float bottomRightRadius) const
{
	if (!rect.IsValid())
		return;

	// row by row as _FillTopRounded() fills it, in blocks of the drawing's
	// pixels: a footprint that reaches past what is drawn leaves pixels
	// nobody paints
	const float u = pixel_unit();
	const PixelGrid g(rect, u);
	const int32 height = (int32)floorf((rect.Height() + 1) / u);
	for (int32 row = 0; row < height; row++) {
		const float insetLeft = corner_inset(leftRadius / u, row);
		const float insetRight = std::max(corner_inset(rightRadius / u, row),
			corner_inset(bottomRightRadius / u, height - 1 - row));
		region->Include(BRect(g.Left(insetLeft), g.Top(row),
			g.Right(insetRight), g.TopEnd(row)));
	}
}


void
GonxDecorator::_IncludeShelf(BRegion* region, Tab* tab) const
{
	const BRect& shelf = tab->shelfRect;
	if (!shelf.IsValid())
		return;

	// rows above the band: the right edge slopes down to meet it, in blocks
	// of the drawing's pixels
	const float u = pixel_unit();
	const int32 rows = (int32)((fTopBorder.top - shelf.top) / u);
	const float slope = tab->slope / u;
	for (int32 row = 0; row < rows; row++) {
		const float right = shelf.right
			- roundf(slope * (rows - 1 - row) / rows) * u;
		region->Include(BRect(shelf.left, shelf.top + row * u, right,
			shelf.top + row * u + u - 1));
	}
}


/*!	Fills \a rect with a vertical blend from \a top to \a bottom, rounding
	the two top corners, and outlines its top and sides. The row under the
	top outline and the column inside the left outline get \a highlight.
*/
void
GonxDecorator::_FillTopRounded(BRect rect, float leftRadius,
	float rightRadius, rgb_color top, rgb_color bottom, rgb_color outline,
	rgb_color highlight, float bottomRightRadius)
{
	if (!rect.IsValid())
		return;

	// row by row of the drawing's pixels, each a block u pixels square;
	// insets and radii are counted in them
	const float u = pixel_unit();
	const PixelGrid g(rect, u);
	leftRadius /= u;
	rightRadius /= u;
	bottomRightRadius /= u;

	const int32 height = (int32)floorf((rect.Height() + 1) / u);
	float previousLeft = 0;
	float previousRight = 0;

	for (int32 row = 0; row < height; row++) {
		const float y = g.Top(row);
		const float yEnd = g.TopEnd(row);
		const float insetLeft = corner_inset(leftRadius, row);
		const int32 fromBottom = height - 1 - row;
		const float footInset = corner_inset(bottomRightRadius, fromBottom);
		const float insetRight = std::max(corner_inset(rightRadius, row),
			footInset);
		const float left = g.Left(insetLeft);
		const float right = g.Right(insetRight);

		if (row == 0) {
			fDrawingEngine->FillRect(BRect(left, y, right, yEnd), outline);
			previousLeft = insetLeft;
			previousRight = insetRight;
			continue;
		}

		const rgb_color color = mix(top, bottom,
			height > 1 ? (float)row / (height - 1) : 0);
		fDrawingEngine->FillRect(BRect(left, y, right, yEnd),
			row == 1 ? highlight : color);

		// outline runs that join this row's edge to the previous one
		const float leftEnd = std::max(insetLeft, previousLeft - 1);
		// at the bottom right the curve heads inwards, so join to the row
		// below instead
		float rightJoin = std::max(insetRight, previousRight - 1);
		if (fromBottom < bottomRightRadius) {
			const float below = fromBottom == 0 ? footInset + 2
				: corner_inset(bottomRightRadius, fromBottom - 1);
			rightJoin = std::max(rightJoin, below - 1);
		}
		const float rightStart = g.RightStart(rightJoin);
		fDrawingEngine->FillRect(BRect(left, y, g.LeftEnd(leftEnd), yEnd),
			outline);
		fDrawingEngine->FillRect(BRect(rightStart, y, right, yEnd), outline);

		if (row > 1 && g.LeftEnd(leftEnd + 1) < rightStart) {
			fDrawingEngine->FillRect(BRect(g.Left(leftEnd + 1), y,
				g.LeftEnd(leftEnd + 1), yEnd), highlight);
		}

		previousLeft = insetLeft;
		previousRight = insetRight;
	}
}


void
GonxDecorator::_DrawShelf(Tab* tab, rgb_color base, rgb_color outline,
	rgb_color highlight)
{
	// row by row of the drawing's pixels, each u pixels high
	const float u = pixel_unit();
	const BRect& shelf = tab->shelfRect;
	const int32 rows = (int32)((fTopBorder.top - shelf.top) / u);
	const float slope = tab->slope / u;

	float previousRight = shelf.right;
	for (int32 row = 0; row < rows; row++) {
		const float y = shelf.top + row * u;
		const float yEnd = y + u - 1;
		const float right = shelf.right
			- roundf(slope * (rows - 1 - row) / rows) * u;

		if (row == 0) {
			fDrawingEngine->FillRect(BRect(shelf.left, y, right, yEnd),
				outline);
		} else {
			fDrawingEngine->FillRect(BRect(shelf.left, y, right, yEnd),
				row == 1 ? highlight : base);
			fDrawingEngine->FillRect(BRect(std::min(previousRight + 1,
				right - u + 1), y, right, yEnd), outline);
		}
		previousRight = right;
	}

	// Merge into the band: cover its top outline and highlight rows under
	// the shelf, so only the slope separates the two.
	for (int32 row = 0; row < 2; row++) {
		const float y = fTopBorder.top + row * u;
		if (y > shelf.bottom)
			break;
		fDrawingEngine->FillRect(BRect(shelf.left, y,
			row == 0 ? shelf.right - u : shelf.right, y + u - 1), base);
	}
}


void
GonxDecorator::_DrawResizeKnob(rgb_color base)
{
	// the part of the knob that reaches into the content area
	BRect knob(fResizeRect.left, fResizeRect.top, fFrame.right, fFrame.bottom);
	if (!knob.IsValid())
		return;

	// its lines and ridges a pixel wide at 100%, scaled
	const float u = pixel_unit();
	const rgb_color line = mix(base, fOutlineColor, 0.7f);
	fDrawingEngine->FillRect(knob, base);
	fDrawingEngine->FillRect(BRect(knob.left, knob.top, knob.right,
		knob.top + u - 1), line);
	fDrawingEngine->FillRect(BRect(knob.left, knob.top, knob.left + u - 1,
		knob.bottom), line);

	if (!fTopTab->isFocused)
		return;

	// three ridges across the corner
	const rgb_color light = mix(base, kWhite, 0.5f);
	if (u <= 1) {
		for (int32 i = 1; i <= 3; i++) {
			const float d = i * 4;
			fDrawingEngine->StrokeLine(BPoint(knob.right - d, knob.bottom),
				BPoint(knob.right, knob.bottom - d), fOutlineColor);
			fDrawingEngine->StrokeLine(BPoint(knob.right - d + 1, knob.bottom),
				BPoint(knob.right, knob.bottom - d + 1), light);
		}
		return;
	}

	// a diagonal of blocks from column k from the right on the bottom row
	// up to the right edge
	const PixelGrid g(knob, u);
	auto diagonal = [&](int32 k, rgb_color color) {
		for (int32 t = 0; t <= k; t++) {
			fDrawingEngine->FillRect(BRect(g.RightStart(k - t),
				g.BottomStart(t), g.Right(k - t), g.Bottom(t)) & knob, color);
		}
	};
	for (int32 i = 1; i <= 3; i++) {
		diagonal(i * 4, fOutlineColor);
		diagonal(i * 4 - 1, light);
	}
}


/*!	Draws a 10 x 10 pixel glyph, scaled up by whole pixels for large fonts,
	centred in \a rect on the frame colour; or the 8 x 8 \a smallRows when
	\a rect is too small for it.
*/
void
GonxDecorator::_DrawGlyph(BRect rect, const char* const* rows,
	const char* const* smallRows, bool direct)
{
	if (!rect.IsValid())
		return;

	const bool copyToFront = fDrawingEngine->CopyToFrontEnabled();
	fDrawingEngine->SetCopyToFrontEnabled(direct);

	fDrawingEngine->FillRect(rect, _FrameColor(REGION_TOP_BORDER));

	// the small glyph for a button under 10 of the drawing's pixels
	const int32 count = (rect.Width() + 1) / pixel_unit() < 10 ? 8 : 10;
	if (count == 8)
		rows = smallRows;

	const float pixel = std::max(1.0f, floorf((rect.Width() + 1) / count));
	const BPoint origin(
		rect.left + floorf((rect.Width() + 1 - count * pixel) / 2),
		rect.top + floorf((rect.Height() + 1 - count * pixel) / 2));

	for (int32 y = 0; y < count; y++) {
		for (int32 x = 0; x < count; x++) {
			rgb_color color;
			switch (rows[y][x]) {
				case 'W':
					color = kWhite;
					break;
				case 'S':
					color = kGlyphShadowColor;
					break;
				case 'B':
					color = kBlack;
					break;
				default:
					continue;
			}
			const float left = origin.x + x * pixel;
			const float top = origin.y + y * pixel;
			fDrawingEngine->FillRect(BRect(left, top, left + pixel - 1,
				top + pixel - 1), color);
		}
	}

	fDrawingEngine->SetCopyToFrontEnabled(copyToFront);
}


rgb_color
GonxDecorator::_FrameColor(Region region) const
{
	const rgb_color base = fTopTab != NULL && fTopTab->isFocused
		? fFrameColor : fInactiveFrameColor;

	if (RegionHighlight(region) == HIGHLIGHT_RESIZE_BORDER)
		return mix(base, kResizeHighlightColor, 0.45f);

	return base;
}


extern "C" DecorAddOn*
instantiate_decor_addon(image_id id, const char* name)
{
	return new (std::nothrow) GonxDecorAddOn(id, name);
}


#ifdef GONX_ROUNDED_CORNERS
void
GonxDecorator::GetRoundedShape(std::vector<ShapeRect>& shape) const
{
	GetShape(shape);
	const Geometry geometry = _Geometry();
	RoundedDecorator::RoundShape(shape, fTopTab->look,
		(int32)geometry.frameRadius, (int32)geometry.tabRadius);
}
#endif	// GONX_ROUNDED_CORNERS
