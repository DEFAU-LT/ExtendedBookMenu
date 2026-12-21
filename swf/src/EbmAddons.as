// Extended Book Menu - tabs from other mods (ExtendedBookMenuAPI.h): their rows in the left column, their
// panels (their own swf, loaded into the side panel) and the drawing kit those panels use.
// Copyright (C) 2026 DEFAU7LT. GPL-3.0-or-later (see LICENSE).
//
// The kit (_global.EbmKit), for an add-on's panel swf:
//   version                                       1
//   width, height                                 the panel's room (360 x 630)
//   colors                                        { panel, field, text, muted, gold, danger }
//   Button(parent, x, y, w, h, label, onClick, style) -> MovieClip   style: "field" | "primary" | "danger"
//   SetOn(button, on)                             a button shown pressed (a tool picked)
//   Label(parent, text, x, y, w, h, size, color, font, align) -> TextField
//   SetLabel(textField, text)
//   Rect(parent, x, y, w, h, fill, alpha, line, lineAlpha, radius)
//   Icon(parent, icon, x, y, size, color)         icon: a menu icon's name or "x,y x,y|..." in a 24 box
//   Toast(text)                                   a short message on the menu
//   SetHints(id, hints)                           the footer's keys while the tab is open: [["B", "Brush"], ...]
//   Log(text)                                     a line in ExtendedBookMenu.log
class EbmAddons
{
	var app: ExtendedBookMenu;
	var tabs: Array;   // [{ id, title, sub, icon, swf }]
	var hints: Object; // id -> footer hints

	function EbmAddons(a: ExtendedBookMenu)
	{
		app = a;
		tabs = [];
		hints = {};
		var self: EbmAddons = this;
		var kit: Object = {};
		kit.version = 1;
		kit.width = 360;
		kit.height = 630;
		kit.colors = { panel: ExtendedBookMenu.PANEL, field: ExtendedBookMenu.FIELD, text: ExtendedBookMenu.TEXT, muted: ExtendedBookMenu.MUTED,
			gold: ExtendedBookMenu.GOLD, danger: ExtendedBookMenu.DANGER };
		kit.Button = function(parent: MovieClip, x: Number, y: Number, w: Number, h: Number, label: String, onClick: Function, style: String): MovieClip {
			return self.app.Button(parent, x, y, w, h, label, onClick, style != undefined ? style : "field");
		};
		kit.SetOn = function(b: MovieClip, bOn: Boolean): Void { self.app.SetOn(b, bOn); };
		kit.Label = function(parent: MovieClip, text: String, x: Number, y: Number, w: Number, h: Number, size: Number, color: Number, font: String,
			align: String): TextField {
			return EbmDraw.Label(parent, text, x, y, w, h, size, color, font != undefined ? font : "$EverywhereFont", align != undefined ? align : "left");
		};
		kit.SetLabel = function(tf: TextField, text: String): Void { EbmDraw.SetLabel(tf, text); };
		kit.Rect = function(parent: MovieClip, x: Number, y: Number, w: Number, h: Number, fill: Number, alpha: Number, line: Number, lineAlpha: Number,
			r: Number): Void {
			EbmDraw.Rect(parent, x, y, w, h, fill, alpha, line, lineAlpha, r);
		};
		kit.Icon = function(parent: MovieClip, icon: String, x: Number, y: Number, size: Number, color: Number): Void {
			EbmDraw.Icon(parent, icon, x, y, size, color);
		};
		kit.Toast = function(text: String): Void { self.app.Toast(text); };
		kit.SetHints = function(id: String, list: Array): Void {
			self.hints[id] = list;
			if (self.app.tab == id)
				self.app.RenderFooter();
		};
		kit.Log = function(text: String): Void { self.app.Log(text); };
		_global["EbmKit"] = kit;
	}

	function SetTabs(list): Void
	{
		tabs = list instanceof Array ? list : [];
	}

	function Find(id: String): Object
	{
		for (var i: Number = 0; i < tabs.length; i++)
			if (tabs[i].id == id)
				return tabs[i];
		return undefined;
	}

	function Title(id: String): String
	{
		var t: Object = Find(id);
		return t != undefined ? String(t.title).toUpperCase() : String(id).toUpperCase();
	}

	function Hints(id: String): Array
	{
		return Find(id) != undefined ? hints[id] : undefined;
	}

	// the rows under the menu's own (after a separator); returns how far down they go
	function BuildRows(y: Number): Number
	{
		if (tabs.length == 0)
			return y;
		var nav: MovieClip = app.nav;
		nav.lineStyle(1, 0xFFFFFF, 10);
		nav.moveTo(26, y + 10);
		nav.lineTo(ExtendedBookMenu.NAV_W - 26, y + 10);
		y += 21;
		for (var i: Number = 0; i < tabs.length; i++) {
			var t: Object = tabs[i];
			app.navRows[t.id] = app.NavRow(t.id, t.icon != undefined && t.icon != "" ? t.icon : "brush", t.title, t.sub, y);
			y += 79;
		}
		return y;
	}

	// the open tab's panel: its swf, loaded under the title line
	function Render(id: String): Boolean
	{
		var t: Object = Find(id);
		if (t == undefined)
			return false;
		var holder: MovieClip = app.body.createEmptyMovieClip("addon", app.body.getNextHighestDepth());
		holder._y = 60;
		holder.loadMovie(t.swf);
		return true;
	}
}
