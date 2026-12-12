/*
 * Copyright 2026, idumych.
 * Distributed under the terms of the MIT License.
 *
 * Window decorator after the "Reactionary ME" KDE Plasma theme (Die4Ever,
 * store.kde.org/p/2331482) and its Windows ME Aurorae decoration: a four
 * pixel bevelled grey frame, a title bar shading from navy to light blue,
 * and square bevelled minimize, zoom and close buttons at its right end.
 */
#ifndef REACTIONARY_DECORATOR_H
#define REACTIONARY_DECORATOR_H


#include <Region.h>

#include "Decorator.h"
#include "DecorManager.h"

// Only a composited app_server has this; without it the corners stay square.
#if __has_include("RoundedDecorator.h")
#	include "RoundedDecorator.h"
#	define REACTIONARY_ROUNDED_CORNERS
#endif


class Desktop;


class ReactionaryDecorAddOn : public DecorAddOn {
public:
								ReactionaryDecorAddOn(image_id id,
									const char* name);

protected:
	virtual	Decorator*			_AllocateDecorator(DesktopSettings& settings,
									BRect rect, Desktop* desktop);

private:
			// read when the add-on loads: Power Theme reloads it to change this
			bool				fBeOSTabs;
};


class ReactionaryDecorator : public Decorator
#ifdef REACTIONARY_ROUNDED_CORNERS
	, public RoundedDecorator
#endif
{
public:
#ifdef REACTIONARY_ROUNDED_CORNERS
	virtual	void				GetRoundedShape(
									std::vector<ShapeRect>& shape) const;
#endif

	struct Geometry {
		float					unit;
			// how many pixels across a pixel of the 100% drawing is
		float					border;
		float					titleHeight;
		float					buttonWidth;
		float					buttonHeight;
		float					buttonMargin;
			// between the buttons and the title bar's edges
		float					closeGap;
			// between the close button and the others
		float					titleInset;
		float					cornerLength;
			// how far a corner's resize area reaches along each border
	};

								ReactionaryDecorator(
									DesktopSettings& settings, BRect frame,
									Desktop* desktop, bool beosTabs);
	virtual						~ReactionaryDecorator();

	virtual	void				Draw(BRect updateRect);
	virtual	void				Draw();

	virtual	Region				RegionAt(BPoint where, int32& tab) const;

	virtual	void				UpdateColors(DesktopSettings& settings);

protected:
	virtual	void				_DoLayout();
	virtual	void				_DoOutlineLayout();

	virtual	void				_DrawFrame(BRect rect);
	virtual	void				_DrawOutlineFrame(BRect rect);

	virtual	void				_DrawTab(Decorator::Tab* tab, BRect rect);
	virtual	void				_DrawTitle(Decorator::Tab* tab, BRect rect);
	virtual	void				_DrawButtons(Decorator::Tab* tab,
									const BRect& invalid);
	virtual	void				_DrawClose(Decorator::Tab* tab, bool direct,
									BRect rect);
	virtual	void				_DrawMinimize(Decorator::Tab* tab,
									bool direct, BRect rect);
	virtual	void				_DrawZoom(Decorator::Tab* tab, bool direct,
									BRect rect);

	virtual	void				_SetTitle(Decorator::Tab* tab,
									const char* string,
									BRegion* updateRegion = NULL);
	virtual	void				_SetFocus(Decorator::Tab* tab);
	virtual	bool				_SetTabLocation(Decorator::Tab* tab,
									float location, bool isShifting,
									BRegion* updateRegion = NULL);
	virtual	bool				_SetSettings(const BMessage& settings,
									BRegion* updateRegion = NULL);

	virtual	void				_UpdateFont(DesktopSettings& settings);

	virtual	void				_MoveBy(BPoint offset);
	virtual	void				_ResizeBy(BPoint offset, BRegion* dirty);

	virtual	bool				_AddTab(DesktopSettings& settings,
									int32 index = -1,
									BRegion* updateRegion = NULL);
	virtual	bool				_RemoveTab(int32 index,
									BRegion* updateRegion = NULL);
	virtual	bool				_MoveTab(int32 from, int32 to, bool isMoving,
									BRegion* updateRegion = NULL);

	virtual	void				_GetFootprint(BRegion* region);

private:
#ifdef REACTIONARY_ROUNDED_CORNERS
			void				_StrokeRoundedFrame();
			void				_StrokeRoundedTab(Decorator::Tab* tab);
#endif
			bool				_HasTab() const;
			bool				_IsSmall() const;
			bool				_HasResizeGrip() const;
			Geometry			_Geometry() const;
			void				_LayoutTabs(const Geometry& geometry);
			void				_LayoutTabButtons(Decorator::Tab* tab,
									const BRect& title,
									const Geometry& geometry);
			BRect				_TitleRect(const Decorator::Tab* tab) const;
			float				_TabWidth(const Decorator::Tab* tab,
									const Geometry& geometry) const;
			void				_DrawTabFrame(BRect rect);

			void				_DrawBevel(BRect rect, rgb_color topLeft,
									rgb_color bottomRight, float width = 1);
			float				_GlyphPixel(const BRect& rect,
									const BRect& inside) const;
			void				_DrawButton(Decorator::Tab* tab, bool direct,
									BRect rect, bool pressed,
									const char* const* glyph);
			void				_DrawResizeGrip(BRect invalid);

private:
			// a tab as wide as the title on top of the frame, as on BeOS,
			// instead of a title bar across the window
			bool				fBeOSTabs;

			rgb_color			fFocusTabColor;
			rgb_color			fFocusTextColor;
			rgb_color			fNonFocusTabColor;
			rgb_color			fNonFocusTextColor;

			// The frame, from the window border colour. On a dark one, its
			// bevels are derived from it, instead of Windows' fixed greys.
			rgb_color			fFrameFace;
			rgb_color			fFrameLight;
			rgb_color			fFrameShadow;
			rgb_color			fFrameDarkShadow;
			rgb_color			fFrameEdge;
			rgb_color			fInactiveGradientEnd;
};


#endif	// REACTIONARY_DECORATOR_H
