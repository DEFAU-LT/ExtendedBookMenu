// Extended Book Menu - the interface on the open book (Interface/ExtendedBookMenu/ExtendedBookMenu.swf).
// Copyright (C) 2026 DEFAU7LT. GPL-3.0-or-later (see LICENSE).
//
// Loaded by the plugin into the Book Menu's own movie (_root.ebm_holder), over whatever bookmenu.swf
// is installed. Everything is drawn in code (no library symbols). Laid out for 1920x1080 and scaled to
// the menu's visible frame. Talks to the plugin with skse.plugins.ExtendedBookMenu.Call(command, ...);
// the plugin calls OnState / OnKey / OnToast / Toggle / OnBookmarksChanged on the holder.
// Every step that can go wrong is logged to ExtendedBookMenu.log (lines starting "swf:").

class ExtendedBookMenu
{
	static var VERSION: String = "1.0.0";
	static var W: Number = 1920;
	static var H: Number = 1080;

	// colours
	static var PANEL: Number = 0x0E0E0F;
	static var FIELD: Number = 0x141416;
	static var TEXT: Number = 0xE9E6DF;
	static var MUTED: Number = 0xB9B4AA;
	static var GOLD: Number = 0xD8C9A3;
	static var DANGER: Number = 0xF0A9A9;

	// name, font, how much bigger its sample is drawn: Flash measures a font's line, not its letters,
	// and the letters fill that line very differently from font to font
	static var FONTS: Array = [["Handwritten", "$HandwrittenFont", 0.95], ["Book", "$SkyrimBooks", 1.35], ["Everywhere", "$EverywhereFont", 1.05],
		["Daedric", "$DaedricFont", 0.85], ["Dragon", "$DragonFont", 1.35], ["Dwemer", "$DwemerFont", 0.85], ["Falmer", "$FalmerFont", 1.25],
		["Mage Script", "$MageScriptFont", 1.25]];
	static var SIZES: Array = [14, 16, 18, 20, 22, 24, 26, 28, 32, 36, 40];
	static var PALETTE: Array = [0x1B1712, 0x3A2E1E, 0x6B4A2B, 0x8B5A2B, 0x7A1F1A, 0xA33A2E, 0xC9A24A, 0xE0C27A,
		0x2D4A2A, 0x4F7A3A, 0x23365E, 0x4C6E9E, 0x5B2A6E, 0x8E5AA8, 0x555555, 0xFFFFFF];

	var holder: MovieClip;  // the clip the plugin made (our timeline)
	var ui: MovieClip;      // everything, in 1920x1080 units
	var plugin: Object;     // skse.plugins.ExtendedBookMenu

	var state: Object;
	var shown: Boolean = false;  // set by SetShown at the start (true: Intro plays)
	var over: Boolean = false;
	var tab: String = "write";

	var header: MovieClip;
	var fmtBar: MovieClip;
	var nav: MovieClip;
	var side: MovieClip;
	var footer: MovieClip;
	var toastClip: MovieClip;
	var toastTimer: Number = 0;
	var mouseSeen: Boolean = false;

	// format bar choices
	var fontIndex: Number = 0;
	var sizeIndex: Number = 5;
	var color: Number = 0x1B1712;
	var recent: Array;
	var align: String = "left";

	// lists
	var bookmarks: Array;
	var pictures: Array;
	var picturePick: Number = -1;
	var pictureSize: Number = 1;
	var imports: Array;
	var importPick: Number = -1;
	var importReplace: Boolean = false;
	var looks: Array;
	var look: Number = 0;
	var listTop: Number = 0;
	var newTitle: String = "Untitled journal";
	var exportMarkdown: Boolean = true;

	// animations: { mc, prop, from, to, start, ms, done }
	var tweens: Array;
	var vanillaHidden: Array;  // bookmenu.swf clips we hide under our footer

	// text editing in our own fields (keys come from the plugin)
	var tabs: EbmTabs;  // the side panel's tabs (their own class: one class may hold 32 KB of code)
	var addons: EbmAddons;  // other mods' tabs
	var editing: Object;  // { text, onDone, render }

	static function main(mc: MovieClip): Void
	{
		var app: ExtendedBookMenu = new ExtendedBookMenu(mc);
	}

	function ExtendedBookMenu(mc: MovieClip)
	{
		holder = mc;
		tweens = [];
		vanillaHidden = [];
		recent = [0x6B4A2B, 0x7A1F1A, 0x23365E];
		bookmarks = [];
		pictures = [];
		imports = [];
		looks = [];
		var g: Object = _global["skse"];
		plugin = g != undefined && g["plugins"] != undefined ? g["plugins"]["ExtendedBookMenu"] : undefined;
		if (plugin == undefined || plugin["Call"] == undefined) {
			// nothing to talk to: the plugin is missing (or SKSE did not register us); nothing to log to either
			trace("ExtendedBookMenu: skse.plugins.ExtendedBookMenu.Call not found");
			return;
		}
		var self: ExtendedBookMenu = this;
		holder.OnState = function(s: Object): Void { self.OnState(s); };
		holder.OnKey = function(code: Number, ch: Number): Void { self.OnKey(code, ch); };
		holder.OnToast = function(text: String): Void { self.Toast(text); };
		holder.Toggle = function(): Void { self.SetShown(!self.shown); };
		holder.OnClosing = function(): Void { self.Outro(); };
		holder.OnBookmarksChanged = function(): Void { if (self.tab == "marks") self.LoadTab(); };

		tabs = new EbmTabs(this);
		addons = new EbmAddons(this);
		ui = holder.createEmptyMovieClip("ui", 1);
		Fit();
		var info: String = "stage " + Stage.width + "x" + Stage.height + ", holder at " + Math.round(holder._x) + "," + Math.round(holder._y) +
			" scale " + Math.round(ui._xscale) + "%";
		state = Call("ready", VERSION, info);
		if (state == undefined) {
			Log("ready: the plugin returned no state");
			state = {};
		}
		Build();
		SetShown(state.startVisible != false);
		holder.onEnterFrame = function(): Void { self.Frame(); };
		var listener: Object = {};
		listener.onMouseMove = function(): Void { self.TrackMouse(); };
		Mouse.addListener(listener);
		Log("interface built (" + Math.round(ui._xscale) + "% of 1920x1080)");
	}

	// --- plugin ----------------------------------------------------------------------------------
	function Call(cmd: String, a, b, c): Object
	{
		if (plugin == undefined)
			return undefined;
		return plugin.Call(cmd, a, b, c);
	}

	function Log(text: String): Void
	{
		if (plugin != undefined)
			plugin.Call("log", text);
	}

	// a command with a {ok, message} reply: the message shown
	function Run(cmd: String, a, b, c): Boolean
	{
		var r: Object = Call(cmd, a, b, c);
		if (r == undefined) {
			Log(cmd + ": no reply");
			return false;
		}
		if (r.message != undefined && r.message != "")
			Toast(r.message);
		return r.ok == true;
	}

	// the menu's visible frame: our 1920x1080 scaled into it
	function Fit(): Void
	{
		var stage: Object = _global["Stage"];
		var vr: Object = stage != undefined ? stage["visibleRect"] : undefined;
		var x: Number = 0, y: Number = 0, w: Number = Stage.width, h: Number = Stage.height;
		if (vr != undefined && vr.width > 0) {
			x = vr.x;
			y = vr.y;
			w = vr.width;
			h = vr.height;
		}
		var p: Object = { x: x, y: y };
		holder.globalToLocal(p);
		var scale: Number = Math.min(w / W, h / H) * 100;
		ui._xscale = ui._yscale = scale;
		ui._x = p.x + (w - W * scale / 100) / 2;
		ui._y = p.y + (h - H * scale / 100) / 2;
	}

	function OnState(s: Object): Void
	{
		if (s == undefined)
			return;
		state = s;
		RenderHeader();
		RenderFooter();
	}

	function SetShown(bOn: Boolean): Void
	{
		var was: Boolean = shown;
		shown = bOn;
		if (bOn) {
			ui._visible = true;
			Intro();
		} else {
			ClosePopup();
			EndEdit(false);
			SetOver(false);
			if (was) {
				var self: ExtendedBookMenu = this;
				Tween(ui, "_alpha", ui._alpha, 0, 160, 0, function(): Void { if (!self.shown) self.ui._visible = false; });
			} else
				ui._visible = false;
		}
		HideVanillaBar(bOn);
		Call("shown", bOn);
	}

	// --- animation ------------------------------------------------------------------------------
	function Tween(mc: MovieClip, prop: String, from: Number, to: Number, ms: Number, delay: Number, done: Function): Void
	{
		for (var i: Number = tweens.length - 1; i >= 0; i--)
			if (tweens[i].mc == mc && tweens[i].prop == prop)
				tweens.splice(i, 1);  // a newer one replaces it
		mc[prop] = from;
		tweens.push({ mc: mc, prop: prop, from: from, to: to, start: getTimer() + (delay != undefined ? delay : 0), ms: ms, done: done });
	}

	function RunTweens(): Void
	{
		if (tweens.length == 0)
			return;
		var now: Number = getTimer();
		for (var i: Number = tweens.length - 1; i >= 0; i--) {
			var t: Object = tweens[i];
			var k: Number = (now - t.start) / t.ms;
			if (k < 0)
				continue;
			if (k >= 1) {
				t.mc[t.prop] = t.to;
				tweens.splice(i, 1);
				if (t.done != undefined)
					t.done();
				continue;
			}
			var e: Number = 1 - Math.pow(1 - k, 3);  // ease out
			t.mc[t.prop] = t.from + (t.to - t.from) * e;
		}
	}

	// the menu comes in: each part slides from its edge and fades in
	function Intro(): Void
	{
		Tween(ui, "_alpha", ui._visible && ui._alpha > 0 && ui._alpha < 100 ? ui._alpha : 0, 100, 220, 0);
		Tween(header, "_y", -60, 0, 320, 0);
		Tween(footer, "_y", 1006 + 50, 1006, 320, 0);
		Tween(nav, "_x", 40 - 70, 40, 360, 60);
		Tween(nav, "_alpha", 0, 100, 300, 60);
		Tween(fmtBar, "_x", ExtendedBookMenu.FMT_X + 70, ExtendedBookMenu.FMT_X, 360, 90);
		Tween(fmtBar, "_alpha", 0, 100, 300, 90);
		Tween(side, "_x", ExtendedBookMenu.SIDE_X + 70, ExtendedBookMenu.SIDE_X, 360, 120);
		Tween(side, "_alpha", 0, 100, 300, 120);
	}

	// the book is closing: each part slides back to its edge and fades (the reverse of Intro)
	function Outro(): Void
	{
		ClosePopup();
		EndEdit(false);
		SetOver(false);
		Tween(side, "_x", side._x, ExtendedBookMenu.SIDE_X + 70, 220, 0);
		Tween(side, "_alpha", side._alpha, 0, 200, 0);
		Tween(fmtBar, "_x", fmtBar._x, ExtendedBookMenu.FMT_X + 70, 220, 20);
		Tween(fmtBar, "_alpha", fmtBar._alpha, 0, 200, 20);
		Tween(nav, "_x", nav._x, 40 - 70, 220, 40);
		Tween(nav, "_alpha", nav._alpha, 0, 200, 40);
		Tween(header, "_y", header._y, -60, 240, 60);
		Tween(footer, "_y", footer._y, 1006 + 50, 240, 60);
		Tween(ui, "_alpha", ui._alpha, 0, 260, 60);
		Log("closing: the bars slide away");
	}

	// bookmenu.swf's own bottom bar ("M1 M2 Turn Pages") shows through our footer: hidden while ours shows
	function HideVanillaBar(hide: Boolean): Void
	{
		if (hide && vanillaHidden.length == 0) {
			var names: String = "";
			for (var k: String in _root) {
				var c = _root[k];
				if (typeof(c) != "movieclip" || c == holder)
					continue;
				names += (names == "" ? "" : ", ") + k + (c._visible ? "" : " (hidden)");
				if (k.toLowerCase().indexOf("bottom") >= 0 && c._visible) {
					c._visible = false;
					vanillaHidden.push(c);
				}
			}
			Log("bookmenu.swf clips: " + (names == "" ? "(none)" : names) + "; hidden under our footer: " + vanillaHidden.length);
		} else if (!hide) {
			for (var i: Number = 0; i < vanillaHidden.length; i++)
				vanillaHidden[i]._visible = true;
			vanillaHidden = [];
		}
	}

	function Frame(): Void
	{
		RunTweens();
		if (toastTimer > 0) {
			toastTimer--;
			if (toastTimer == 0)
				toastClip._visible = false;
			else if (toastTimer < 20)
				toastClip._alpha = toastTimer * 5;
		}
	}

	function TrackMouse(): Void
	{
		if (!mouseSeen) {
			mouseSeen = true;
			Log("first mouse move seen (the menu gets the mouse)");
		}
		if (!shown) {
			SetOver(false);
			return;
		}
		var x: Number = _root._xmouse, y: Number = _root._ymouse;
		var bOn: Boolean = header.hitTest(x, y, true) || fmtBar.hitTest(x, y, true) || nav.hitTest(x, y, true) || side.hitTest(x, y, true) ||
			footer.hitTest(x, y, true);
		SetOver(bOn);
	}

	function SetOver(bOn: Boolean): Void
	{
		if (bOn == over)
			return;
		over = bOn;
		Call("over", bOn);
	}








	// a button: a clip with a hover background; onClick on release
	function Button(parent: MovieClip, x: Number, y: Number, w: Number, h: Number, label: String, onClick: Function, style: String): MovieClip
	{
		var mc: MovieClip = parent.createEmptyMovieClip("b" + (EbmDraw.nameCounter++), parent.getNextHighestDepth());
		mc._x = x;
		mc._y = y;
		var bg: MovieClip = mc.createEmptyMovieClip("bg", 1);
		var fill: Number = style == "primary" ? GOLD : style == "danger" ? 0x3A1616 : FIELD;
		var textColor: Number = style == "primary" ? 0x141413 : style == "danger" ? DANGER : TEXT;
		var line: Number = style == "primary" ? GOLD : 0xFFFFFF;
		// the hit shape: drawn on the button clip itself (a child clip's shape does not count in
		// Scaleform, so before only the label in the middle reacted)
		EbmDraw.Rect(mc, 0, 0, w, h, 0, 0, undefined, 0, 0);
		var draw: Function = function(hover: Boolean, bOn: Boolean): Void {
			bg.clear();
			var lineAlpha: Number = bOn ? 60 : hover ? 45 : 18;
			EbmDraw.Rect(bg, 0, 0, w, h, bOn ? 0x2A2A2E : (hover && style != "primary" ? 0x1E1E21 : fill), style == "primary" && hover ? 85 : 100,
				line, lineAlpha, 3);
		};
		mc.draw = draw;
		mc.isOn = false;
		draw(false, false);
		if (label != undefined && label != "")
			mc.label = EbmDraw.Label(mc, label, 0, (h - 22) / 2, w, 24, 15, textColor, style == "primary" ? "$EverywhereMediumFont" : "$EverywhereFont", "center");
		mc.onRollOver = function(): Void { this.draw(true, this.isOn); };
		mc.onRollOut = mc.onReleaseOutside = function(): Void { this.draw(false, this.isOn); };
		var self: ExtendedBookMenu = this;
		mc.onRelease = function(): Void {
			this.draw(true, this.isOn);
			if (self.editing != undefined)
				self.EndEdit(true);  // a click elsewhere keeps what was typed
			onClick();
		};
		return mc;
	}

	// an invisible button (title, description): a faint line under it on hover says it can be clicked
	function HoverLine(b: MovieClip, x: Number, y: Number, w: Number): Void
	{
		var line: MovieClip = b.createEmptyMovieClip("hoverLine", 8);
		line.lineStyle(1, 0xFFFFFF, 30);
		line.moveTo(x, y);
		line.lineTo(x + w, y);
		line._visible = false;
		var over: Function = b.onRollOver, out: Function = b.onRollOut;
		b.onRollOver = function(): Void { this.hoverLine._visible = true; over.call(this); };
		b.onRollOut = b.onReleaseOutside = function(): Void { this.hoverLine._visible = false; out.call(this); };
	}

	function SetOn(b: MovieClip, bOn: Boolean): Void
	{
		b.isOn = bOn;
		b.draw(false, bOn);
	}

	function Panel(name: String, x: Number, y: Number, w: Number, h: Number, depth: Number): MovieClip
	{
		var mc: MovieClip = ui.createEmptyMovieClip(name, depth);
		mc._x = x;
		mc._y = y;
		EbmDraw.Rect(mc, 0, 0, w, h, PANEL, 88, 0xFFFFFF, 8, 6);
		return mc;
	}

	// --- building ---------------------------------------------------------------------------------
	function Build(): Void
	{
		BuildHeader();
		BuildFormatBar();
		BuildNav();
		side = Panel("side", ExtendedBookMenu.SIDE_X, ExtendedBookMenu.SIDE_Y, 400, 700, 4);
		BuildFooter();
		toastClip = ui.createEmptyMovieClip("toast", 20);
		toastClip._visible = false;
		ShowTab("write");
	}

	static var SIDE_X: Number = 1500;  // as wide as the format bar above it
	static var SIDE_Y: Number = 288;  // under the format bar

	var titleField: TextField;
	var descField: TextField;
	var statFields: Array;

	function BuildHeader(): Void
	{
		header = ui.createEmptyMovieClip("header", 1);
		EbmDraw.Rect(header, 0, 0, W, 112, 0x080809, 82, undefined, 0, 0);
		header.lineStyle(1, 0xFFFFFF, 8);
		header.moveTo(0, 112);
		header.lineTo(W, 112);
		EbmDraw.Icon(header, "book", 48, 30, 52, TEXT);
		header.lineStyle(1, 0xFFFFFF, 22);
		header.moveTo(124, 28);
		header.lineTo(124, 84);
		var self: ExtendedBookMenu = this;
		// the texts sit inside their buttons: a text field over a button would take its clicks
		var titleHit: MovieClip = Button(header, 140, 16, 720, 44, "", function(): Void { self.EditTitle(); }, "flat");
		titleHit.bg._alpha = 0;
		HoverLine(titleHit, 8, 41, 704);
		titleField = EbmDraw.Label(titleHit, "", 8, 4, 700, 40, 28, TEXT, "$EverywhereMediumFont", "left");
		var descHit: MovieClip = Button(header, 140, 62, 720, 32, "", function(): Void { self.EditDesc(); }, "flat");
		descHit.bg._alpha = 0;
		HoverLine(descHit, 8, 29, 704);
		descField = EbmDraw.Label(descHit, "", 8, 3, 700, 28, 16, MUTED, "$EverywhereFont", "left");

		statFields = [];
		var labels: Array = [["page", "Pages"], ["mark", "Bookmarks"], ["clock", ""], ["pin", "Location"]];
		var widths: Array = [170, 170, 330, 230];
		var x: Number = W - 48;
		for (var i: Number = labels.length - 1; i >= 0; i--) {
			x -= widths[i];
			header.lineStyle(1, 0xFFFFFF, 14);
			header.moveTo(x, 34);
			header.lineTo(x, 78);
			EbmDraw.Icon(header, labels[i][0], x + 24, 44, 24, 0xCFC8B8);
			var top: TextField = EbmDraw.Label(header, labels[i][1], x + 60, 34, widths[i] - 66, 24, 15, TEXT, "$EverywhereFont", "left");
			var bottom: TextField = EbmDraw.Label(header, "", x + 60, 58, widths[i] - 66, 22, 14, MUTED, "$EverywhereFont", "left");
			statFields[i] = [top, bottom];
		}
		RenderHeader();
	}

	function RenderHeader(): Void
	{
		if (titleField == undefined || state == undefined)
			return;
		if (editing == undefined || editing.what != "title")
			EbmDraw.SetLabel(titleField, String(state.title != undefined ? state.title : "").toUpperCase());
		if (editing == undefined || editing.what != "desc")
			EbmDraw.SetLabel(descField, state.desc != undefined && state.desc != "" ? state.desc : "Add a description...");
		EbmDraw.SetLabel(statFields[0][1], state.pages);
		EbmDraw.SetLabel(statFields[1][1], String(state.bookmarks));
		EbmDraw.SetLabel(statFields[2][0], state.now);
		EbmDraw.SetLabel(statFields[2][1], state.written);
		EbmDraw.SetLabel(statFields[3][1], state.where != undefined && state.where != "" ? state.where : "-");
	}

	var fontButton: MovieClip;
	var sizeButton: MovieClip;
	var colorSwatch: MovieClip;
	var recentClips: Array;
	var alignButtons: Object;

	// the format bar: two rows on the right, beside the book (the 3D book is drawn over this movie,
	// so nothing may drop down over it); the lists open right under their buttons
	static var FMT_X: Number = 1500;
	static var FMT_Y: Number = 124;
	static var FMT_W: Number = 400;
	static var FMT_H: Number = 152;

	function BuildFormatBar(): Void
	{
		var self: ExtendedBookMenu = this;
		fmtBar = Panel("fmt", ExtendedBookMenu.FMT_X, ExtendedBookMenu.FMT_Y, ExtendedBookMenu.FMT_W, ExtendedBookMenu.FMT_H, 2);
		// row 1: font, size, style
		var x: Number = 16;
		EbmDraw.Label(fmtBar, "FONT FAMILY", x, 10, 170, 16, 11, MUTED, "$EverywhereFont", "left");
		fontButton = Button(fmtBar, x, 28, 140, 40, FONTS[fontIndex][0] + "  v", function(): Void { self.OpenFontList(); }, "field");
		x += 150;
		EbmDraw.Label(fmtBar, "SIZE", x, 10, 60, 16, 11, MUTED, "$EverywhereFont", "left");
		sizeButton = Button(fmtBar, x, 28, 56, 40, SIZES[sizeIndex] + " v", function(): Void { self.OpenSizeList(); }, "field");
		x += 64;
		EbmDraw.Label(fmtBar, "STYLE", x, 10, 150, 16, 11, MUTED, "$EverywhereFont", "left");
		var styles: Array = [["B", "bold"], ["I", "italic"], ["U", "underline"], ["S", "cross"], ["", "black"]];
		for (var i: Number = 0; i < styles.length; i++) {
			var sb: MovieClip = Button(fmtBar, x + i * 33, 28, 30, 40, styles[i][0], MakeFormat(styles[i][1], ""), "field");
			if (styles[i][1] == "black")
				EbmDraw.Swatch(sb, 7, 16, 16, 8, TEXT);  // blacked out: a bar of ink over the words
		}
		// row 2: colour, alignment, page break
		x = 16;
		EbmDraw.Label(fmtBar, "TEXT COLOR", x, 80, 150, 16, 11, MUTED, "$EverywhereFont", "left");
		colorSwatch = Button(fmtBar, x, 98, 40, 40, "", function(): Void { self.OpenPalette(); }, "field");
		recentClips = [];
		for (var r: Number = 0; r < 3; r++)
			recentClips[r] = Button(fmtBar, x + 46 + r * 30, 105, 26, 26, "", MakeRecent(r), "field");
		RenderColors();
		x += 144;
		EbmDraw.Label(fmtBar, "ALIGNMENT", x, 80, 200, 16, 11, MUTED, "$EverywhereFont", "left");
		alignButtons = {};
		var aligns: Array = ["left", "center", "right", "justify"];
		for (var a: Number = 0; a < aligns.length; a++) {
			var b: MovieClip = Button(fmtBar, x + a * 34, 98, 30, 40, "", MakeAlign(aligns[a]), "field");
			EbmDraw.Icon(b, "align" + aligns[a], 6, 11, 18, TEXT);
			alignButtons[aligns[a]] = b;
		}
		var vb: MovieClip = Button(fmtBar, x + 4 * 34 + 4, 98, 30, 40, "", function(): Void {
			self.Toast("Vertical centring is not in this version yet");
			self.Log("vertical centre: not implemented (needs a page-level format in the framework)");
		}, "field");
		EbmDraw.Icon(vb, "vcenter", 6, 11, 18, MUTED);
		SetOn(alignButtons[align], true);
		EbmDraw.Label(fmtBar, "PAGE", ExtendedBookMenu.FMT_W - 52, 80, 50, 16, 11, MUTED, "$EverywhereFont", "left");
		var pb: MovieClip = Button(fmtBar, ExtendedBookMenu.FMT_W - 52, 98, 40, 40, "", function(): Void { self.Run("pagebreak"); }, "field");
		EbmDraw.Icon(pb, "pagebreak", 9, 9, 22, TEXT);
	}

	function MakeFormat(kind: String, value: String): Function
	{
		var self: ExtendedBookMenu = this;
		return function(): Void { self.Run("format", kind, value); };
	}

	function MakeAlign(a: String): Function
	{
		var self: ExtendedBookMenu = this;
		return function(): Void {
			if (self.Run("format", "align", a)) {
				self.SetOn(self.alignButtons[self.align], false);
				self.align = a;
				self.SetOn(self.alignButtons[a], true);
			}
		};
	}

	function MakeRecent(i: Number): Function
	{
		var self: ExtendedBookMenu = this;
		return function(): Void { self.UseColor(self.recent[i]); };
	}

	function RenderColors(): Void
	{
		EbmDraw.Swatch(colorSwatch, 6, 6, 28, 28, color);
		for (var i: Number = 0; i < recentClips.length; i++)
			EbmDraw.Swatch(recentClips[i], 3, 3, 20, 20, recent[i]);
	}


	function Hex(c: Number): String
	{
		var s: String = c.toString(16).toUpperCase();
		while (s.length < 6)
			s = "0" + s;
		return s;
	}

	function UseColor(c: Number): Void
	{
		if (!Run("format", "color", Hex(c)))
			return;
		if (c != color) {
			var list: Array = [color];
			for (var i: Number = 0; i < recent.length && list.length < 3; i++)
				if (recent[i] != c && recent[i] != color)
					list.push(recent[i]);
			recent = list;
			color = c;
		}
		RenderColors();
	}

	// --- pickers (font, size, colour): shown in the right panel in place of the tab ------------------
	var picker: String = "";  // "", "font", "size", "color"
	var hexField: TextField;

	function ClosePopup(): Void
	{
		picker = "";
	}

	// shown in the Write tab, under its content; the same button again closes it
	function OpenPicker(kind: String): Void
	{
		var next: String = (picker == kind && tab == "write") ? "" : kind;
		EndEdit(false);
		if (tab != "write")
			ShowTab("write");
		picker = next;
		RenderSide();
	}

	function OpenFontList(): Void { OpenPicker("font"); }
	function OpenSizeList(): Void { OpenPicker("size"); }
	function OpenPalette(): Void { OpenPicker("color"); }

	function ChooseFont(i: Number): Void
	{
		if (Run("format", "font", FONTS[i][1])) {
			fontIndex = i;
			EbmDraw.SetLabel(fontButton.label, FONTS[i][0] + "  v");
		}
		RenderSide();  // the picker stays open (until another tab)
	}

	var sizeField: TextField;

	// a typed size (6 to 96)
	function ChooseSizeValue(v: Number): Void
	{
		if (isNaN(v) || v < 6 || v > 96) {
			Toast("A size from 6 to 96");
			RenderSide();
			return;
		}
		v = Math.round(v);
		if (Run("format", "size", String(v)))
			EbmDraw.SetLabel(sizeButton.label, v + " v");
		RenderSide();
	}

	function ChooseSize(i: Number): Void
	{
		if (Run("format", "size", String(SIZES[i]))) {
			sizeIndex = i;
			EbmDraw.SetLabel(sizeButton.label, SIZES[i] + " v");
		}
		RenderSide();  // the picker stays open (until another tab)
	}

	// --- left menu ----------------------------------------------------------------------------------
	var navRows: Object;
	static var NAV_W: Number = 300;  // the left menu (the book needs the room between the two columns)

	function BuildNav(): Void
	{
		addons.SetTabs(state.addonTabs);
		var extra: Number = addons.tabs.length > 0 ? 21 + addons.tabs.length * 79 : 0;
		nav = Panel("nav", 40, 196, ExtendedBookMenu.NAV_W, 6 * 79 + 21 + extra, 3);  // the rows and separators: no band under the last row
		navRows = {};
		var rows: Array = [["write", "pen", "Write", "Pages, spacing and undo"], ["marks", "mark", "Bookmarks", "Mark and jump to pages"],
			["pics", "pic", "Pictures", "Place an image on the page"], ["-"], ["new", "newbook", "New book", "Browse looks and create"],
			["import", "importfile", "Import", "Bring in a .txt or .md file"], ["export", "exportfile", "Export", "Save the book as .txt or .md"]];
		var y: Number = 0;
		for (var i: Number = 0; i < rows.length; i++) {
			if (rows[i][0] == "-") {
				nav.lineStyle(1, 0xFFFFFF, 10);
				nav.moveTo(26, y + 10);
				nav.lineTo(ExtendedBookMenu.NAV_W - 26, y + 10);
				y += 21;
				continue;
			}
			navRows[rows[i][0]] = NavRow(rows[i][0], rows[i][1], rows[i][2], rows[i][3], y);
			y += 79;
		}
		addons.BuildRows(y);
	}

	function NavRow(id: String, icon: String, title: String, sub: String, y: Number): MovieClip
	{
		var self: ExtendedBookMenu = this;
		var mc: MovieClip = nav.createEmptyMovieClip("row_" + id, nav.getNextHighestDepth());
		mc._y = y;
		var bg: MovieClip = mc.createEmptyMovieClip("bg", 1);
		EbmDraw.Rect(mc, 0, 0, ExtendedBookMenu.NAV_W - 2, 79, 0, 0, undefined, 0, 0);  // hit area
		EbmDraw.Icon(mc, icon, 26, 22, 28, TEXT);
		EbmDraw.Label(mc, title, 74, 18, ExtendedBookMenu.NAV_W - 90, 24, 16, TEXT, "$EverywhereMediumFont", "left");
		EbmDraw.Label(mc, sub, 74, 42, ExtendedBookMenu.NAV_W - 90, 20, 13, 0xA9A49A, "$EverywhereFont", "left");
		mc.draw = function(hover: Boolean): Void {
			bg.clear();
			if (self.tab == id)
				EbmDraw.FadeRect(bg, 0, 0, ExtendedBookMenu.NAV_W - 2, 79, 11);
			else if (hover)
				EbmDraw.FadeRect(bg, 0, 0, ExtendedBookMenu.NAV_W - 2, 79, 8);
		};
		mc.onRollOver = function(): Void { this.draw(true); };
		mc.onRollOut = mc.onReleaseOutside = function(): Void { this.draw(false); };
		mc.onRelease = function(): Void { self.ShowTab(id); };
		return mc;
	}

	// --- right panel per tab ------------------------------------------------------------------------
	var body: MovieClip;
	function TabTitle(id: String): String
	{
		// tab ids "new" / "import" / "export" are AS2 keywords, so no object-literal map here
		if (id == "write") return "WRITE";
		if (id == "marks") return "BOOKMARKS";
		if (id == "pics") return "PICTURES";
		if (id == "new") return "NEW BOOK";
		if (id == "import") return "IMPORT";
		if (id == "export") return "EXPORT";
		return addons.Title(id);
	}

	function PickerTitle(): String
	{
		return picker == "font" ? "FONT FAMILY" : picker == "size" ? "SIZE" : "TEXT COLOR";
	}

	function ShowTab(id: String): Void
	{
		ClosePopup();
		EndEdit(false);
		var old: String = tab;
		tab = id;
		for (var k: String in navRows)
			navRows[k].draw(false);
		var r: Object = Call("tab", id);
		if (id == "new" && r != undefined && typeof(r) == "number")
			look = Number(r);
		listTop = (id == "new" && look >= 0) ? Math.floor(look / 9) * 9 : 0;  // New book opens on the book's own page
		LoadTab();
		RenderFooter();
	}

	function LoadTab(): Void
	{
		if (tab == "marks")
			bookmarks = ToArray(Call("bookmarks"));
		else if (tab == "pics")
			pictures = ToArray(Call("pictures"));
		else if (tab == "import")
			imports = ToArray(Call("imports"));
		else if (tab == "new" && looks.length == 0)
			looks = ToArray(Call("looks"));
		RenderSide();
	}

	static function ToArray(v): Array
	{
		if (v instanceof Array)
			return v;
		return [];
	}

	function RenderSide(): Void
	{
		if (body != undefined)
			body.removeMovieClip();
		body = side.createEmptyMovieClip("body", 2);
		body._x = 20;  // the tab's content is laid out 360 wide: centred in the 400 of the panel
		Tween(body, "_alpha", 0, 100, 200, 0);
		EbmDraw.Label(body, TabTitle(tab), 24, 22, 300, 18, 12, MUTED, "$EverywhereFont", "left");
		body.lineStyle(1, 0xFFFFFF, 10);
		body.moveTo(24, 48);
		body.lineTo(336, 48);
		if (tab == "write")
			tabs.RenderWrite();
		else if (tab == "marks")
			tabs.RenderMarks();
		else if (tab == "pics")
			tabs.RenderPictures();
		else if (tab == "new")
			tabs.RenderLooks();
		else if (tab == "import")
			tabs.RenderImport();
		else if (tab == "export")
			tabs.RenderExport();
		else
			addons.Render(tab);
	}











	var newTitleField: TextField;


	function CreateBook(): Void
	{
		if (look < 0)
			Toast("Pick a look first (" + state.keyPrev + " / " + state.keyNext + ")");
		else
			Run("create", look, newTitle);
	}


	function SetLook(i: Number, dir: Number): Void
	{
		var r = Call("look", i, dir);
		if (r != undefined && typeof(r) == "number")
			look = Number(r);
		if (look >= 0 && (look < listTop || look >= listTop + 9))
			listTop = Math.floor(look / 9) * 9;  // the grid follows A / D to the pick's page
		RenderSide();
	}




	// --- footer: the keys, always shown -------------------------------------------------------------
	var hintsClip: MovieClip;
	var hintsKey: String = "";

	function BuildFooter(): Void
	{
		footer = ui.createEmptyMovieClip("footer", 5);
		footer._y = 1006;
		EbmDraw.Rect(footer, 0, 0, W, 74, 0x080809, 86, undefined, 0, 0);
		footer.lineStyle(1, 0xFFFFFF, 14);
		footer.moveTo(0, 0);
		footer.lineTo(W, 0);
		RenderFooter();
	}

	function RenderFooter(): Void
	{
		if (footer == undefined || state == undefined)
			return;
		var hints: Array = addons.Hints(tab);
		if (hints != undefined) {
			// an add-on's tab: its own keys, and the see-through book (to draw what is behind it)
			hints = hints.concat([["Left / Right", "Turn pages"], [state.keySeeThrough, "See-through"]]);
		} else if (tab == "new")
			hints = [[state.keyPrev + " / Left", "Previous book"], [state.keyNext + " / Right", "Next book"], ["Enter", "Create"], ["Esc", "Back to the book"]];
		else
			hints = [[state.keyWrite, "Write"], ["Esc", state.writing ? "Stop writing" : "Close"], ["Left / Right", "Turn pages"], ["Right drag", "Turn"],
				["Ctrl+Right drag", "Move"], ["R / Ctrl+R", "Reset"], [state.keyClose, "Close / open"], [state.keySeeThrough, "See-through"],
				[state.keyToggle, "Hide menu"]];
		var key: String = hints.join("|");
		if (key == hintsKey && hintsClip != undefined)
			return;  // unchanged: not rebuilt (the state comes every 2 s)
		hintsKey = key;
		if (hintsClip != undefined)
			hintsClip.removeMovieClip();
		hintsClip = footer.createEmptyMovieClip("hints", 2);
		var x: Number = 48;
		var gap: Number = hints.length > 9 ? 20 : 30;  // a long list (an add-on's keys and ours) sits closer
		for (var i: Number = 0; i < hints.length; i++) {
			var k: String = hints[i][0];
			var kw: Number = Math.max(30, k.length * 9 + 16);
			if (x + kw + 9 + String(hints[i][1]).length * 8 > W - 270)
				break;  // no room left before "Saved with your game"
			EbmDraw.Rect(hintsClip, x, 24, kw, 26, 0, 0, 0xFFFFFF, 35, 3);
			EbmDraw.Label(hintsClip, k, x, 27, kw, 22, 13, TEXT, "$EverywhereFont", "center");
			var t: TextField = EbmDraw.Label(hintsClip, hints[i][1], x + kw + 9, 25, 200, 24, 15, TEXT, "$EverywhereFont", "left");
			t.autoSize = "left";
			x += kw + 9 + t.textWidth + gap;
		}
		hintsClip.beginFill(0x9BBF7A, 100);
		hintsClip.moveTo(W - 250, 37);
		hintsClip.curveTo(W - 246, 33, W - 242, 37);
		hintsClip.curveTo(W - 246, 41, W - 250, 37);
		hintsClip.endFill();
		EbmDraw.Label(hintsClip, "Saved with your game", W - 234, 25, 200, 24, 15, MUTED, "$EverywhereFont", "left");
	}

	function Toast(text: String): Void
	{
		if (toastClip == undefined || text == undefined || text == "")
			return;
		toastClip.removeMovieClip();
		toastClip = ui.createEmptyMovieClip("toast", 20);
		var w: Number = Math.max(240, text.length * 9 + 60);
		EbmDraw.Rect(toastClip, (W - w) / 2, 940, w, 46, 0x101012, 94, 0xFFFFFF, 25, 4);
		EbmDraw.Label(toastClip, text, (W - w) / 2, 951, w, 26, 16, TEXT, "$EverywhereFont", "center");
		toastClip._alpha = 100;
		toastClip._visible = true;
		toastTimer = 150;  // about 5 s at 30 fps
	}

	// --- our text fields: keys from the plugin -----------------------------------------------------
	function EditTitle(): Void
	{
		var self: ExtendedBookMenu = this;
		if (state.canRename != true) {
			Toast("Only books you made can be renamed");
			return;
		}
		BeginEdit("title", state.title, function(t: String): Void {
			if (self.Run("title", t))
				self.state.title = t;
			self.RenderHeader();
		}, titleField);
	}

	function EditDesc(): Void
	{
		var self: ExtendedBookMenu = this;
		BeginEdit("desc", state.desc != undefined ? state.desc : "", function(t: String): Void {
			if (self.Run("desc", t))
				self.state.desc = t;
			self.RenderHeader();
		}, descField);
	}

	function BeginEdit(what: String, text: String, onDone: Function, field: TextField): Void
	{
		EndEdit(false);
		editing = { what: what, text: text != undefined ? text : "", onDone: onDone, field: field };
		Call("focus", true);
		ShowEdit();
	}

	function ShowEdit(): Void
	{
		if (editing == undefined)
			return;
		var f: TextField = editing.field;
		EbmDraw.SetLabel(f, (editing.what == "hex" ? "#" : "") + editing.text + "|");
	}

	function EndEdit(keep: Boolean): Void
	{
		if (editing == undefined)
			return;
		var e: Object = editing;
		editing = undefined;
		Call("focus", false);
		if (keep)
			e.onDone(e.text);
		else {
			RenderHeader();
			if (e.what == "hex")
				EbmDraw.SetLabel(e.field, "#" + Hex(color));
			if (e.what == "newtitle")
				RenderSide();
		}
	}

	function OnKey(code: Number, ch: Number): Void
	{
		if (editing != undefined) {
			if (ch > 0) {
				if (editing.text.length < (editing.what == "desc" ? 200 : editing.what == "hex" ? 6 : editing.what == "size" ? 2 : 60))
					editing.text += String.fromCharCode(ch);
			} else if (code == 0x0E || code == 0xD3)
				editing.text = editing.text.substr(0, Math.max(0, editing.text.length - 1));
			else if (code == 0x1C || code == 0x9C)
				EndEdit(true);
			else if (code == 0x01)
				EndEdit(false);
			ShowEdit();
			return;
		}
		if (tab == "new") {
			if (code == 0x01)
				ShowTab("write");
			else if (code == 0x1C || code == 0x9C)
				CreateBook();
			else if (looks.length > 0 && (code == 0xCB || code == 0xCD)) {
				// the plugin sends the previous / next look keys as Left / Right
				var dir: Number = code == 0xCB ? -1 : 1;
				var to: Number = look < 0 ? (dir > 0 ? 0 : looks.length - 1) : (look + dir + looks.length) % looks.length;
				SetLook(to, dir);
			}
		}
	}
}
