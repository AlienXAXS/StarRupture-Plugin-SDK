#pragma once

// Draws the rows of a Go to item search list, so every window that shows the
// list looks the same: the result row (tick, icon, name, dim hint, distance),
// the locations block under a ticked target, and the search field with its
// clear button.
//
// Header-only and compiled into each plugin that includes it: nothing here
// crosses a DLL boundary, and it reaches no other plugin's code. Each plugin
// draws with the copy it was built against. It only calls IModLoaderImGui and
// IPluginHooks members that exist at interface 77.
//
// The data comes from the Go to item API (plugin_go_to_item.h): SearchRows for
// the rows and ListTargetSources for the locations, both read on the game
// thread (see "Threads and RELOAD" there). Drawing runs on the render
// callback, which must not call that API: copy the rows in your tick, draw the
// copy, and have each Draw call report a click in an Action. Run the Action in
// your next tick (TrackTarget, UntrackTarget, SelectTargetSource,
// AddTargetPick, RemoveTargetPick).
//
// Row and Location borrow their strings: a pointer must stay valid until the
// draw call that gets it returns, so point it into the copy you keep (for
// example GoToSearchRow::key). The drawer copies nothing per row and keeps
// nothing after it returns.
//
// IDs: every function takes an idScope, pushed on ImGui's ID stack for the
// call. Two windows that draw the same rows, or one window that draws a row
// twice, give each a different scope. For a row or a location block, the
// target's key makes a good scope.
//
// Icons: a row's iconId is a PluginImageId. The drawer asks hooks->Images for
// the picture each frame, keeps no texture handle, and reserves the space while
// the picture is not ready. Where there is no image table the rows draw without
// icons.
//
//   // In the render callback, inside the plugin's window:
//   GoToItemRows::Action action;
//   const float rowHeight = GoToItemRows::RowHeight(imgui, hooks);
//   // ... for each row, after its Selectable:
//   GoToItemRows::DrawResultRow(imgui, hooks, row.key, row, rowHeight, capTip, action);

#include "plugin_images.h"
#include "plugin_interface.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

namespace GoToItemRows
{
	// ImGuiTableColumnFlags_WidthStretch and ImGuiTableColumnFlags_WidthFixed
	constexpr int kColumnWidthStretch = 1 << 3;
	constexpr int kColumnWidthFixed = 1 << 4;
	// ImGuiStyleVar_CellPadding is 17 in Dear ImGui 1.89 and later, which the loader ships.
	constexpr int kStyleVarCellPadding = 17;
	// ImGuiStyleVar_Alpha
	constexpr int kStyleVarAlpha = 0;

	// One result row. kind is GOTO_KIND_*; the strings may be empty or null.
	struct Row
	{
		uint32_t    kind = 0;
		const char* key = "";
		const char* name = "";
		const char* hint = "";               // dim text after the name
		uint32_t    iconId = 0;              // 0 = none
		float       nearestMeters = -1.0f;   // < 0 = no location known yet
		bool        tracked = false;         // ticked
		bool        full = false;            // the tracked set is at its cap: an unticked box cannot be ticked
		bool        showCheckbox = true;     // false: the tick column stays, empty (a list that cannot track)
		bool        showDistance = true;     // false: the distance column stays, empty (no dim "-" for an unknown distance either)
	};

	// One location of a target.
	struct Location
	{
		uint64_t    sourceKey = 0;           // GoToSource::sourceKey
		const char* name = "";               // may be empty
		float       distanceMeters = -1.0f;  // < 0 = unknown
		bool        picked = false;          // ticked: this location has its own tracker
	};

	// What the player clicked this frame; op None when nothing. Set only on a
	// click, so it may hold a copy of the key.
	struct Action
	{
		enum class Op { None, Track, Untrack, Select, AddPick, RemovePick } op = Op::None;
		uint32_t    kind = 0;
		std::string key;
		uint64_t    sourceKey = 0;           // Select, AddPick, RemovePick; Select: 0 = the nearest
	};

	// The columns of the table DrawLocations draws its rows into: a fixed tick
	// column, a stretch name column, a fixed column for the Locations/Close button
	// and the distances, and a fixed column for "Only". Columns the caller's own
	// table has between them stay empty. The defaults match BeginLocationsTable:
	// four columns, 0 to 3. A caller whose own table is laid out differently
	// passes its own Columns.
	struct Columns
	{
		int tick = 0;
		int name = 1;
		int distance = 2;
		int only = 3;
	};

	namespace detail
	{
		inline void Set(Action& out, Action::Op op, uint32_t kind, const char* key, uint64_t sourceKey)
		{
			out.op = op;
			out.kind = kind;
			out.key = key ? key : "";
			out.sourceKey = sourceKey;
		}

		inline const char* Safe(const char* text)
		{
			return text ? text : "";
		}

		// A checkbox that is disabled while `blocked`, with `tip` as its tooltip. The
		// group keeps the tooltip working over the disabled checkbox. Returns true
		// when the box was clicked; `ticked` then holds the new state. When given,
		// `tipShown` is set to true if `tip` was shown as the tooltip this frame.
		inline bool GuardedCheckbox(IModLoaderImGui* imgui, const char* id, bool& ticked, bool blocked, const char* tip,
			bool* tipShown = nullptr)
		{
			imgui->BeginGroup();
			if (blocked)
				imgui->BeginDisabled(true);
			const bool clicked = imgui->Checkbox(id, &ticked);
			if (blocked)
				imgui->EndDisabled();
			imgui->EndGroup();
			if (blocked && tip && tip[0] && imgui->IsItemHovered())
			{
				imgui->SetTooltip(tip);
				if (tipShown)
					*tipShown = true;
			}
			return clicked;
		}

		template <class Hooks>
		bool ImagesThere(Hooks* hooks)
		{
			return hooks && PluginImages::detail::ImageTable(hooks) != nullptr;
		}
	}

	// How far down a cell's content, contentHeight tall, moves to sit in the middle
	// of a row rowHeight tall (whole pixels, never up).
	inline float CentreOffset(float rowHeight, float contentHeight)
	{
		const float spare = (rowHeight - contentHeight) * 0.5f;
		return spare > 0.0f ? std::floor(spare) : 0.0f;
	}

	// Moves the cursor down so the next widget sits in the middle of a row rowHeight tall.
	inline void CentreInRow(IModLoaderImGui* imgui, float rowHeight)
	{
		const float down = CentreOffset(rowHeight, imgui->GetFrameHeight());
		if (down > 0.0f)
			imgui->SetCursorPosY(imgui->GetCursorPosY() + down);
	}

	// The height of a result row: the frame height, or the icon's height when the
	// rows draw icons and that is taller. Work it out once per frame.
	inline float RowHeight(IModLoaderImGui* imgui, IPluginHooks* hooks)
	{
		const float frame = imgui->GetFrameHeight();
		return detail::ImagesThere(hooks) ? (std::max)(frame, PluginImages::SizeForLines(imgui, 1)) : frame;
	}

	// "85 m", "1.2 km", or "-" when the distance is not known (below 0 or not a
	// number). Writes into out (size bytes, at least 16) and returns it.
	inline const char* FormatDistance(float meters, char* out, size_t size)
	{
		if (!std::isfinite(meters) || meters < 0.0f)
			snprintf(out, size, "-");
		// 999.5 and up would round to "1000 m": it is 1.0 km.
		else if (meters >= 999.5f)
			snprintf(out, size, "%.1f km", meters / 1000.0f);
		else
			snprintf(out, size, "%.0f m", meters);
		return out;
	}

	inline std::string FormatDistance(float meters)
	{
		char text[32];
		return FormatDistance(meters, text, sizeof(text));
	}

	// The text cut to fit maxWidth, ending in "..." when it is cut. measure(const
	// char*) gives a text's width in pixels. Returns `text` itself when it fits,
	// the cut text (in buf, bufSize bytes) when it does not, and "" when not even
	// the dots fit. Cuts only between UTF-8 characters, and drops spaces before the
	// dots. A cut text longer than bufSize - 4 bytes is cut there first.
	template <class Measure>
	const char* FitText(const char* text, float maxWidth, Measure&& measure, char* buf, size_t bufSize)
	{
		text = detail::Safe(text);
		if (measure(text) <= maxWidth)
			return text;
		if (bufSize < 8)
			return "";

		const size_t length = std::strlen(text);
		// The start of the character a byte index falls in.
		const auto snap = [text](size_t i) {
			while (i > 0 && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80)
				--i;
			return i;
		};
		// text[0, n) plus the dots, measured.
		const auto fits = [&](size_t n) {
			std::memcpy(buf, text, n);
			std::memcpy(buf + n, "...", 4);
			return measure(buf) <= maxWidth;
		};
		if (!fits(0))
			return "";

		// The longest prefix whose text plus the dots fits.
		size_t low = 0, high = snap((std::min)(length, bufSize - 4));
		while (low < high)
		{
			size_t mid = snap((low + high + 1) / 2);
			if (mid <= low)
			{
				mid = low + 1;
				while ((static_cast<unsigned char>(text[mid]) & 0xC0) == 0x80)
					++mid;
			}
			if (fits(mid))
				low = mid;
			else
				high = snap(mid - 1);
		}
		size_t kept = low;
		while (kept > 0 && text[kept - 1] == ' ')
			--kept;
		std::memcpy(buf, text, kept);
		std::memcpy(buf + kept, "...", 4);
		return buf;
	}

	// Measures a text's width in pixels.
	using MeasureFn = std::function<float(const std::string&)>;

	inline std::string FitText(const std::string& text, float maxWidth, const MeasureFn& measure)
	{
		std::string buf(text.size() + 8, '\0');
		const char* shown = FitText(text.c_str(), maxWidth,
			[&measure](const char* s) { return measure(std::string(s)); }, buf.data(), buf.size());
		return shown;
	}

	// Draws text cut to the width left on the line, ending in "..." when it is cut,
	// in the dim colour when `dim`. Returns true when the whole text was drawn. An
	// empty result still submits an item (an empty line), so a cursor move the
	// caller makes before the text has an item to attach to.
	inline bool TextFitted(IModLoaderImGui* imgui, const char* text, bool dim)
	{
		float availX = 0.0f, availY = 0.0f;
		imgui->GetContentRegionAvail(&availX, &availY);
		text = detail::Safe(text);
		char buf[256];
		const char* shown = FitText(text, availX, [imgui](const char* s) {
			float w = 0.0f, h = 0.0f;
			imgui->CalcTextSize(s, &w, &h, false, -1.0f);
			return w;
		}, buf, sizeof(buf));
		if (dim)
			imgui->TextDisabled(shown);
		else
			imgui->Text(shown);
		return shown == text;
	}

	namespace detail
	{
		inline void DrawDistance(IModLoaderImGui* imgui, float meters)
		{
			char text[32];
			FormatDistance(meters, text, sizeof(text));
			if (meters < 0.0f)
				imgui->TextDisabled(text);
			else
				imgui->Text(text);
		}
	}

	// Draws a row of an optional icon and the text drawText draws. Where there is
	// no image library the text is drawn alone, lined up with the row's checkbox.
	// id must be unique among the rows of the window.
	template <class Fn>
	void DrawIconRow(IModLoaderImGui* imgui, IPluginHooks* hooks, const char* id, uint32_t iconId, Fn&& drawText)
	{
		if (detail::ImagesThere(hooks))
			PluginImages::IconRow(imgui, hooks, id, iconId, 1, drawText);
		else
		{
			imgui->AlignTextToFramePadding();
			drawText();
		}
	}

	// One result row: a tick, the icon and name with a dim hint, the distance. Call
	// it right after the row's Selectable (SpanAllColumns | AllowOverlap, rowHeight
	// tall), still on its line. Each row is its own small table; the tick and the
	// distance size to their content, so the distance ends flush with the right
	// edge on every row. A row scrolled out of view is skipped.
	//
	// The tick is blocked (with capTip as its tooltip) while row.full and the row is
	// not ticked. A click on it sets `out` to Track or Untrack for the row. With
	// row.showCheckbox false the tick column keeps its width and stays empty, so the
	// names line up with a list that has ticks. With row.showDistance false the
	// distance column stays empty. A click on the row itself is the caller's own,
	// from the Selectable.
	//
	// rowTip (borrowed, may be null) is shown while the row or its tick is hovered.
	// While capTip is shown for a blocked tick, rowTip is not, so two tooltips never
	// overlap.
	inline void DrawResultRow(IModLoaderImGui* imgui, IPluginHooks* hooks, const char* idScope, const Row& row,
		float rowHeight, const char* capTip, Action& out, const char* rowTip = nullptr)
	{
		// The list draws every row, so a row scrolled out of the region is skipped:
		// its selectable is already in place and the content would only cost time.
		if (!imgui->IsItemVisible())
			return;

		// The caller's Selectable is the last item here; later items replace it.
		const bool rowHovered = imgui->IsItemHovered();
		bool capTipShown = false;
		bool tickHovered = false;

		imgui->PushIDStr(detail::Safe(idScope));
		// The row table sits on the list's selectable, so it takes no vertical cell
		// padding: the highlight band then matches the row's height.
		imgui->SameLine(0.0f, 0.0f);
		imgui->PushStyleVarY(kStyleVarCellPadding, 0.0f);
		if (!imgui->BeginTable("##result", 3, 0))
		{
			imgui->PopStyleVar(1);
			imgui->PopID();
			return;
		}
		imgui->TableSetupColumn("##track", kColumnWidthFixed, 0.0f);
		imgui->TableSetupColumn("##name", kColumnWidthStretch, 1.0f);
		imgui->TableSetupColumn("##distance", kColumnWidthFixed, 0.0f);

		// The name goes first. A table cell starts with the text baseline the cells
		// before it left (the checkbox's frame padding), which would push the icon
		// row's centred text down; the cells may be filled in any order.
		imgui->TableNextRow(0, 0.0f);
		imgui->TableSetColumnIndex(1);
		DrawIconRow(imgui, hooks, "##icon", row.iconId, [&] {
			// SameLine returns to the line the icon row started on, above the name
			// where the row centred it; the hint goes back to the name's own Y.
			const float nameY = imgui->GetCursorPosY();
			const bool whole = TextFitted(imgui, row.name, false);
			if (whole && row.hint && row.hint[0])
			{
				imgui->SameLine(0.0f, -1.0f);
				imgui->SetCursorPosY(nameY);
				TextFitted(imgui, row.hint, true);
			}
		});

		imgui->TableSetColumnIndex(0);
		CentreInRow(imgui, rowHeight);
		if (row.showCheckbox)
		{
			bool ticked = row.tracked;
			// At the cap an unticked row cannot be ticked.
			if (detail::GuardedCheckbox(imgui, "##track", ticked, !row.tracked && row.full, capTip, &capTipShown))
				detail::Set(out, ticked ? Action::Op::Track : Action::Op::Untrack, row.kind, row.key, 0);
			tickHovered = imgui->IsItemHovered();
		}
		else
			imgui->Dummy(imgui->GetFrameHeight(), imgui->GetFrameHeight());

		imgui->TableSetColumnIndex(2);
		CentreInRow(imgui, rowHeight);
		if (row.showDistance)
		{
			imgui->AlignTextToFramePadding();
			detail::DrawDistance(imgui, row.nearestMeters);
		}
		imgui->EndTable();
		imgui->PopStyleVar(1);
		imgui->PopID();

		if (rowTip && rowTip[0] && !capTipShown && (rowHovered || tickHovered))
			imgui->SetTooltip(rowTip);
	}

	// Starts a table for DrawLocations when the caller has none of its own: four
	// columns, tick, name, distance and "Only", which is the default Columns.
	// Returns false when the table is not shown; otherwise end it with EndTable.
	inline bool BeginLocationsTable(IModLoaderImGui* imgui, const char* id)
	{
		if (!imgui->BeginTable(id, 4, 0))
			return false;
		imgui->TableSetupColumn("##tick", kColumnWidthFixed, 0.0f);
		imgui->TableSetupColumn("##name", kColumnWidthStretch, 1.0f);
		imgui->TableSetupColumn("##distance", kColumnWidthFixed, 0.0f);
		imgui->TableSetupColumn("##only", kColumnWidthFixed, 0.0f);
		return true;
	}

	namespace detail
	{
		// What is followed now, in three parts: "Nearest: ", "Base" and ", 71 m"; or
		// "Location: ..."; or one whole text ("3 locations picked", or a note that
		// none is known) with the name and tail empty.
		struct LocationText
		{
			char head[48];
			char name[160];
			char tail[32];
		};

		inline void LocationLabel(const Location* locations, int count, LocationText& out)
		{
			out.head[0] = out.name[0] = out.tail[0] = '\0';
			if (count <= 0)
			{
				snprintf(out.head, sizeof(out.head), "No location known yet");
				return;
			}
			int picks = 0;
			for (int i = 0; i < count; ++i)
				if (locations[i].picked)
					++picks;
			if (picks > 1)
			{
				snprintf(out.head, sizeof(out.head), "%u %s picked", static_cast<unsigned>(picks), "locations");
				return;
			}
			const Location* shown = &locations[0];
			for (int i = 0; i < count; ++i)
				if (locations[i].picked)
					shown = &locations[i];
			char distance[32];
			FormatDistance(shown->distanceMeters, distance, sizeof(distance));
			const char* name = Safe(shown->name);
			snprintf(out.head, sizeof(out.head), "%s: ", picks ? "Location" : "Nearest");
			snprintf(out.name, sizeof(out.name), "%s", name);
			snprintf(out.tail, sizeof(out.tail), "%s%s", name[0] ? ", " : "", distance);
		}

		// Draws "head distance" cut to the width left on the line: the head ("Nearest:")
		// shortens first and the distance stays. A distance wider than the line is
		// clipped by the cell.
		inline void DrawHeadAndDistance(IModLoaderImGui* imgui, const char* head, const char* distance)
		{
			float availX = 0.0f, availY = 0.0f;
			imgui->GetContentRegionAvail(&availX, &availY);
			char full[160];
			const auto width = [&](const char* text) {
				float w = 0.0f, h = 0.0f;
				imgui->CalcTextSize(text, &w, &h, false, -1.0f);
				return w;
			};
			snprintf(full, sizeof(full), "%s%s", head, distance);
			if (width(full) > availX)
			{
				char cut[sizeof(LocationText::head) + 4];
				const char* shown = FitText(head, availX, [&](const char* h) {
					char line[160];
					snprintf(line, sizeof(line), "%s %s", h, distance);
					return width(line);
				}, cut, sizeof(cut));
				snprintf(full, sizeof(full), shown[0] ? "%s %s" : "%s%s", shown, distance);
			}
			imgui->TextDisabled(full);
		}

		// Draws the location line cut to the width left on it. When it does not fit,
		// the name is cut first (with "..."), then the head, and the distance last.
		inline void DrawLocationLine(IModLoaderImGui* imgui, const Location* locations, int count)
		{
			LocationText text;
			LocationLabel(locations, count, text);
			if (!text.name[0])
			{
				// A name-less line "Nearest: 71 m", or a head alone.
				if (text.tail[0])
					DrawHeadAndDistance(imgui, text.head, text.tail);
				else
					TextFitted(imgui, text.head, true);
				return;
			}

			float availX = 0.0f, availY = 0.0f;
			imgui->GetContentRegionAvail(&availX, &availY);
			char full[320];
			const auto measure = [&](const char* name) {
				snprintf(full, sizeof(full), "%s%s%s", text.head, name, text.tail);
				float w = 0.0f, h = 0.0f;
				imgui->CalcTextSize(full, &w, &h, false, -1.0f);
				return w;
			};
			char fitted[sizeof(text.name) + 4];
			const char* name = FitText(text.name, availX, measure, fitted, sizeof(fitted));
			if (!name[0])
			{
				// Not even the dots fit beside the distance: the name goes.
				DrawHeadAndDistance(imgui, text.head, text.tail + 2);
				return;
			}
			snprintf(full, sizeof(full), "%s%s%s", text.head, name, text.tail);
			imgui->TextDisabled(full);
		}

		// Takes the width of a button in the cell without showing it. The location
		// line uses it to keep the width of the auto-fit "Locations" and "Only"
		// columns the same whether the list is open or closed, so the name column
		// does not change width: an empty tick slot (Dummy) does this for the tick
		// column, but a button's width is the label plus the style's padding, which
		// the interface does not give, so the button itself is submitted with the
		// label of the real one. It is disabled, so it takes no input.
		inline void ReserveButton(IModLoaderImGui* imgui, const char* label, bool smallButton)
		{
			imgui->BeginDisabled(true);
			imgui->PushStyleVarFloat(kStyleVarAlpha, 0.0f);
			if (smallButton)
				imgui->SmallButton(label);
			else
				imgui->Button(label);
			imgui->PopStyleVar(1);
			imgui->EndDisabled();
		}
	}

	// The locations block of one target: a line with what is followed now ("Nearest:
	// X, 71 m") and a Locations/Close button, and while `open` the Nearest tick and
	// one row per location (a tick, its name, its distance and "Only").
	//
	// It adds rows to the table the caller has open, in the columns `columns` names
	// (a caller with no table of its own uses BeginLocationsTable and the default
	// Columns; a caller with another layout passes its own). `locations` is the
	// target's locations as ListTargetSources gives them, with the ticked ones
	// marked: the nearest first, then any ticked ones beyond them. A location
	// with x = y = z = 0 and distanceMeters below 0 has no known position; its
	// distance column shows a dim "-". A distance below 0 on its own means only
	// the distance is unknown.
	// `locations` may be null only when `count` is 0. `open` is the
	// caller's, flipped by the button and kept between frames. idScope must differ
	// per target. A click sets `out` to Select (Nearest, or Only on a location) or
	// AddPick or RemovePick (a tick), carrying the target's kind and key. A
	// location's tick is blocked (capTip as its tooltip) while target.full and it is
	// not ticked.
	inline void DrawLocations(IModLoaderImGui* imgui, const char* idScope, const Row& target,
		const Location* locations, int count, bool& open, const char* capTip, Action& out,
		const Columns& columns = Columns())
	{
		if (count < 0 || !locations)
			count = 0;
		imgui->PushIDStr(detail::Safe(idScope));

		// The location line: what is followed now, and the list to change it.
		imgui->TableNextRow(0, 0.0f);
		// An empty tick slot, as DrawResultRow keeps, so an auto-fit tick column holds
		// its width and this line stays put whether the list is open or closed.
		imgui->TableSetColumnIndex(columns.tick);
		imgui->Dummy(imgui->GetFrameHeight(), imgui->GetFrameHeight());
		imgui->TableSetColumnIndex(columns.name);
		imgui->AlignTextToFramePadding();
		detail::DrawLocationLine(imgui, locations, count);

		const bool wasOpen = open;
		if (count > 0)
		{
			imgui->TableSetColumnIndex(columns.distance);
			// The button comes first. A disabled item still takes the hover from any item
			// submitted after it over the same spot, so the reserve below must not be the
			// first one there or "Close" would never see the mouse.
			float x = 0.0f, y = 0.0f;
			imgui->GetCursorScreenPos(&x, &y);
			if (imgui->Button(wasOpen ? "Close" : "Locations"))
				open = !wasOpen;
			if (wasOpen)
			{
				// "Close" is narrower than "Locations": hold the closed width under it.
				imgui->SetCursorScreenPos(x, y);
				detail::ReserveButton(imgui, "Locations##reserve", false);
			}
			// The rows below put "Only" buttons here while the list is open.
			imgui->TableSetColumnIndex(columns.only);
			detail::ReserveButton(imgui, "Only##reserve", true);
		}

		if (wasOpen)
		{
			uint32_t picks = 0;
			for (int i = 0; i < count; ++i)
				if (locations[i].picked)
					++picks;

			// "Nearest" is ticked while nothing is picked; ticking it drops the picks.
			imgui->TableNextRow(0, 0.0f);
			imgui->TableSetColumnIndex(columns.tick);
			bool nearest = picks == 0;
			if (nearest)
				imgui->BeginDisabled(true);
			if (imgui->Checkbox("##nearest", &nearest))
				detail::Set(out, Action::Op::Select, target.kind, target.key, 0);
			if (picks == 0)
				imgui->EndDisabled();
			imgui->TableSetColumnIndex(columns.name);
			imgui->AlignTextToFramePadding();
			TextFitted(imgui, "Nearest", false);

			for (int i = 0; i < count; ++i)
			{
				const Location& s = locations[i];
				char id[40];
				snprintf(id, sizeof(id), "src%llu", static_cast<unsigned long long>(s.sourceKey));
				imgui->PushIDStr(id);
				imgui->TableNextRow(0, 0.0f);
				imgui->TableSetColumnIndex(columns.tick);
				bool ticked = s.picked;
				if (detail::GuardedCheckbox(imgui, "##pick", ticked, !s.picked && target.full, capTip))
					detail::Set(out, ticked ? Action::Op::AddPick : Action::Op::RemovePick, target.kind, target.key, s.sourceKey);

				imgui->TableSetColumnIndex(columns.name);
				imgui->AlignTextToFramePadding();
				TextFitted(imgui, (s.name && s.name[0]) ? s.name : "Location", false);

				// The distance has its own column, so it lines up on every row.
				imgui->TableSetColumnIndex(columns.distance);
				detail::DrawDistance(imgui, s.distanceMeters);

				// "Only" picks this location and drops the others.
				if (!s.picked || picks > 1)
				{
					imgui->TableSetColumnIndex(columns.only);
					if (imgui->SmallButton("Only"))
						detail::Set(out, Action::Op::Select, target.kind, target.key, s.sourceKey);
				}
				imgui->PopID();
			}
		}
		imgui->PopID();
	}

	// What DrawSearchField reports for the frame.
	struct SearchFieldResult
	{
		bool edited = false;                // the text changed: typed, or cleared by the button
		bool cleared = false;               // the clear button was pressed; buf is empty, focus is requested
		bool deactivatedAfterEdit = false;  // Enter was pressed in the field (also true when a click took the focus away)
		bool deactivated = false;           // the field lost the focus this frame, edited or not (Enter, a click elsewhere, Escape)
	};

	// A search field and a clear button on one row: the field takes the width the
	// button leaves. The button is always there (dimmed while the field is empty),
	// so the field never changes width while the player types. buf (bufSize bytes)
	// is the text. `focusRequest` true gives the
	// field the keyboard focus this frame; the clear button sets it, so typing can
	// go on. `id` is the field's label ("##" hides it); `hint` is the grey text
	// shown while it is empty. Highlight or scroll state the caller keeps for the
	// text belongs back at its start when `edited`. Hovering the clear button shows
	// "Clear the search" (not while the button is dimmed). `deactivated` in the
	// result is true on the frame the field loses the focus, edited or not, so a
	// caller can still act on Enter after the field regains focus.
	inline SearchFieldResult DrawSearchField(IModLoaderImGui* imgui, const char* idScope, const char* id,
		char* buf, size_t bufSize, const char* hint, bool& focusRequest)
	{
		SearchFieldResult result;
		if (!buf || bufSize == 0)
			return result;
		imgui->PushIDStr(detail::Safe(idScope));
		// The theme's cell padding is for data tables. The X of 4 is the gap between the
		// field and the clear button. The Y of 0 is deliberate: the row is then as tall as
		// a plain input, not a padded table row.
		imgui->PushStyleVarVec2(kStyleVarCellPadding, 4.0f, 0.0f);
		if (imgui->BeginTable("##search", 2, 0))
		{
			imgui->TableSetupColumn("##field", kColumnWidthStretch, 1.0f);
			imgui->TableSetupColumn("##clear", kColumnWidthFixed, 0.0f);
			imgui->TableNextRow(0, 0.0f);

			imgui->TableSetColumnIndex(0);
			if (focusRequest)
			{
				imgui->SetKeyboardFocusHere(0);
				focusRequest = false;
			}

			imgui->SetNextItemWidth(-FLT_MIN);
			if (imgui->InputTextWithHint(id, detail::Safe(hint), buf, bufSize))
				result.edited = true;
			// Read here, before the button becomes the last item.
			result.deactivatedAfterEdit = imgui->IsItemDeactivatedAfterEdit();
			result.deactivated = imgui->IsItemDeactivated();

			imgui->TableSetColumnIndex(1);
			const bool empty = buf[0] == '\0';
			if (empty)
				imgui->BeginDisabled(true);
			const bool clear = imgui->Button("X##clear");
			if (empty)
				imgui->EndDisabled();
			else if (imgui->IsItemHovered())
				imgui->SetTooltip("Clear the search");
			if (clear)
			{
				buf[0] = '\0';
				focusRequest = true;
				result.edited = true;
				result.cleared = true;
			}
			imgui->EndTable();
		}
		imgui->PopStyleVar(1);
		imgui->PopID();
		return result;
	}
}
