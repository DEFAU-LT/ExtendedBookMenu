// Extended Book Menu - the side panel's tabs (Write, Bookmarks, Pictures, New book, Import, Export).
// Copyright (C) 2026 DEFAU7LT. GPL-3.0-or-later (see LICENSE).
// Split from ExtendedBookMenu (MTASC: at most 32 KB of code per class); app is the interface.

class EbmTabs
{
	var app: ExtendedBookMenu;

	function EbmTabs(a: ExtendedBookMenu)
	{
		app = a;
	}

	function RenderWrite(): Void
	{
		var self: ExtendedBookMenu = app;
		var prev: MovieClip = app.Button(app.body, 24, 66, 40, 40, "", function(): Void { self.Run("pagePrev"); }, "field");
		EbmDraw.Icon(prev, "left", 8, 8, 24, ExtendedBookMenu.TEXT);
		EbmDraw.Label(app.body, "Pages " + app.state.pages, 70, 74, 220, 26, 15, ExtendedBookMenu.TEXT, "$EverywhereFont", "center");
		var next: MovieClip = app.Button(app.body, 296, 66, 40, 40, "", function(): Void { self.Run("pageNext"); }, "field");
		EbmDraw.Icon(next, "right", 8, 8, 24, ExtendedBookMenu.TEXT);
		var undo: MovieClip = app.Button(app.body, 24, 126, 152, 44, "Undo", function(): Void { self.Run("undo"); }, "field");
		var redo: MovieClip = app.Button(app.body, 184, 126, 152, 44, "Redo", function(): Void { self.Run("redo"); }, "field");
		app.Button(app.body, 24, 182, 312, 44, "Start a new page here", function(): Void { self.Run("pagebreak"); }, "field");
		if (app.picker != "") {
			RenderPicker(app.picker, 250);
			return;
		}
		var help: TextField = EbmDraw.Label(app.body, "", 24, 246, 312, 200, 14, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		help.wordWrap = true;
		help.multiline = true;
		EbmDraw.SetLabel(help, app.state.writing ? "You are writing. The format bar changes the selection, or what you type next." :
			"Press " + app.state.keyWrite + " (or click the page) to write. The format bar works while you write.");
	}
	function RenderMarks(): Void
	{
		var self: ExtendedBookMenu = app;
		var rows: Number = 9;
		for (var i: Number = 0; i < rows && app.listTop + i < app.bookmarks.length; i++) {
			var m: Object = app.bookmarks[app.listTop + i];
			var b: MovieClip = app.Button(app.body, 24, 64 + i * 52, 266, 46, "", MakeGo(m.index), "field");
			var tag: MovieClip = b.createEmptyMovieClip("tag", 6);
			tag.beginFill(m.color, 100);
			tag.moveTo(14, 10);
			tag.lineTo(28, 10);
			tag.lineTo(28, 36);
			tag.lineTo(21, 30);
			tag.lineTo(14, 36);
			tag.lineTo(14, 10);
			tag.endFill();
			EbmDraw.Label(b, m.label, 40, 12, 170, 24, 15, ExtendedBookMenu.TEXT, "$EverywhereFont", "left");
			EbmDraw.Label(b, m.page > 0 ? "p. " + m.page : "", 200, 14, 60, 20, 13, ExtendedBookMenu.MUTED, "$EverywhereFont", "right");
			var del: MovieClip = app.Button(app.body, 296, 64 + i * 52, 40, 46, "", MakeRemove(m.index), "field");
			EbmDraw.Icon(del, "x", 10, 13, 20, ExtendedBookMenu.MUTED);
		}
		if (app.bookmarks.length == 0)
			EbmDraw.Label(app.body, "No bookmarks yet", 24, 70, 312, 24, 15, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		Pager(app.bookmarks.length, rows, 540);
		app.Button(app.body, 24, 620, 312, 46, "+ Bookmark these pages", function(): Void {
			if (self.Run("bookmarkAdd", "Page " + String(self.state.pages).split(" ")[0]))
				self.LoadTab();
		}, "field");
	}
	function MakeGo(i: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void { self.Run("bookmarkGo", i); };
	}
	function MakeRemove(i: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void {
			if (self.Run("bookmarkRemove", i))
				self.LoadTab();
		};
	}
	// up / down for a list longer than its rows
	function Pager(count: Number, rows: Number, y: Number): Void
	{
		if (count <= rows)
			return;
		var self: ExtendedBookMenu = app;
		var up: MovieClip = app.Button(app.body, 24, y, 152, 40, "", function(): Void {
			// the first page goes round to the last
			self.listTop = self.listTop > 0 ? Math.max(0, self.listTop - rows) : Math.floor((count - 1) / rows) * rows;
			self.RenderSide();
		}, "field");
		EbmDraw.Icon(up, "up", 64, 8, 24, ExtendedBookMenu.TEXT);
		var down: MovieClip = app.Button(app.body, 184, y, 152, 40, "", function(): Void {
			self.listTop = self.listTop + rows < count ? self.listTop + rows : 0;  // the last page goes round to the first
			self.RenderSide();
		}, "field");
		EbmDraw.Icon(down, "down", 64, 8, 24, ExtendedBookMenu.TEXT);
		EbmDraw.Label(app.body, (app.listTop + 1) + "-" + Math.min(count, app.listTop + rows) + " of " + count, 24, y - 26, 312, 20, 12, ExtendedBookMenu.MUTED, "$EverywhereFont", "center");
	}
	function RenderPictures(): Void
	{
		var self: ExtendedBookMenu = app;
		var per: Number = 9;
		for (var i: Number = 0; i < per && app.listTop + i < app.pictures.length; i++) {
			var idx: Number = app.listTop + i;
			var p: Object = app.pictures[idx];
			var tile: MovieClip = app.Button(app.body, 24 + (i % 3) * 106, 64 + Math.floor(i / 3) * 128, 98, 120, "", MakePick(idx), "field");
			if (idx == app.picturePick)
				app.SetOn(tile, true);
			Thumb(tile, p.src, 6, 6, 86, 86);
			EbmDraw.Label(tile, p.name, 4, 96, 90, 18, 11, ExtendedBookMenu.TEXT, "$EverywhereFont", "center");
		}
		if (app.pictures.length == 0) {
			var none: TextField = EbmDraw.Label(app.body, "", 24, 70, 312, 120, 14, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
			none.wordWrap = true;
			none.multiline = true;
			EbmDraw.SetLabel(none, "No pictures yet. Put PNG files in Data\\Textures\\DynamicBookFramework\\Pictures.");
		}
		// while playing, new pictures go through the inbox (Mod Organizer shows a mod's folder as it was at start)
		app.Button(app.body, 256, 14, 80, 28, "Refresh", function(): Void { self.LoadTab(); }, "field");
		var inbox: TextField = EbmDraw.Label(app.body, "", 24, 654, 312, 40, 11, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		inbox.wordWrap = true;
		inbox.multiline = true;
		EbmDraw.SetLabel(inbox, "Adding pictures while you play: put the PNG in Documents\\My Games\\Skyrim Special Edition\\ExtendedBookMenu\\Pictures, then Refresh.");
		Pager(app.pictures.length, per, 470);
		var sizes: Array = ["Small", "Half page", "Full page"];
		for (var s: Number = 0; s < 3; s++) {
			var b: MovieClip = app.Button(app.body, 24 + s * 106, 540, 98, 40, sizes[s], MakePictureSize(s), "field");
			if (s == app.pictureSize)
				app.SetOn(b, true);
		}
		app.Button(app.body, 24, 600, 312, 48, "Place on the page", function(): Void {
			if (self.picturePick < 0)
				self.Toast("Pick a picture first");
			else
				self.Run("picture", self.picturePick, self.pictureSize);
		}, "primary");
	}
	function MakePick(i: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void {
			self.picturePick = i;
			self.RenderSide();
		};
	}
	function MakePictureSize(s: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void {
			self.pictureSize = s;
			self.RenderSide();
		};
	}
	// a picture loaded by the game's image loader (img://), fitted into the box
	function Thumb(parent: MovieClip, src: String, x: Number, y: Number, w: Number, h: Number): Void
	{
		var self: ExtendedBookMenu = app;
		var holderClip: MovieClip = parent.createEmptyMovieClip("thumb", 7);
		var target: MovieClip = holderClip.createEmptyMovieClip("img", 1);
		var loader: MovieClipLoader = new MovieClipLoader();
		var l: Object = {};
		l.onLoadInit = function(mc: MovieClip): Void {
			var k: Number = Math.min(w / mc._width, h / mc._height);
			if (k > 0 && k < 1000) {
				mc._width *= k;
				mc._height *= k;
			}
			mc._x = x + (w - mc._width) / 2;
			mc._y = y + (h - mc._height) / 2;
		};
		l.onLoadError = function(mc: MovieClip, err: String): Void { self.Log("thumbnail " + src + ": " + err); };
		loader.addListener(l);
		loader.loadClip(src, target);
	}
	function RenderLooks(): Void
	{
		var self: ExtendedBookMenu = app;
		if (app.looks.length == 0) {
			EbmDraw.Label(app.body, "No looks found (see the log)", 24, 70, 312, 24, 15, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
			return;
		}
		// a grid of covers (each look's own texture, cropped to its front cover)
		var per: Number = 9;
		// the page shown is listTop (the arrows move it); a new pick moves it to the pick (SetLook)
		for (var i: Number = 0; i < per && app.listTop + i < app.looks.length; i++) {
			var idx: Number = app.listTop + i;
			var tile: MovieClip = app.Button(app.body, 24 + (i % 3) * 106, 60 + Math.floor(i / 3) * 130, 98, 124, "", MakeLook(idx), "field");
			if (idx == app.look)
				app.SetOn(tile, true);
			CoverTile(tile, idx, 5, 5, 88, 114);
		}
		EbmDraw.Label(app.body, app.look >= 0 ? app.looks[app.look].name : "The open book", 24, 452, 312, 20, 13, ExtendedBookMenu.TEXT, "$EverywhereFont", "center");
		Pager(app.looks.length, per, 500);
		EbmDraw.Label(app.body, "TITLE", 24, 552, 200, 16, 11, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		var tb: MovieClip = app.Button(app.body, 24, 570, 312, 42, "", function(): Void {
			self.BeginEdit("newtitle", self.newTitle, function(t: String): Void { self.newTitle = t; self.RenderSide(); }, self.newTitleField);
		}, "field");
		app.newTitleField = EbmDraw.Label(tb, app.newTitle, 12, 9, 290, 24, 15, ExtendedBookMenu.TEXT, "$EverywhereFont", "left");
		app.Button(app.body, 24, 622, 312, 46, "Create this book", function(): Void { self.CreateBook(); }, "primary");
		EbmDraw.Label(app.body, app.state.keyPrev + " / " + app.state.keyNext + " change the look, Enter creates", 24, 674, 312, 20, 12, ExtendedBookMenu.MUTED, "$EverywhereFont", "center");
	}
	// look a_look's cover in a box: its texture, only the part the front cover uses
	function CoverTile(parent: MovieClip, a_look: Number, x: Number, y: Number, w: Number, h: Number): Void
	{
		var c: Object = app.Call("cover", a_look);
		if (c == undefined || c.ok != true) {
			var t: TextField = EbmDraw.Label(parent, app.looks[a_look].name, x + 4, y + 30, w - 8, 60, 11, ExtendedBookMenu.MUTED, "$EverywhereFont", "center");
			t.wordWrap = true;
			t.multiline = true;
			return;
		}
		var self: ExtendedBookMenu = app;
		var box: MovieClip = parent.createEmptyMovieClip("cover", 7);
		var target: MovieClip = box.createEmptyMovieClip("img", 1);
		var mask: MovieClip = box.createEmptyMovieClip("mask", 2);
		EbmDraw.Rect(mask, x, y, w, h, 0xFFFFFF, 100, undefined, 0, 2);
		target.setMask(mask);
		var loader: MovieClipLoader = new MovieClipLoader();
		var l: Object = {};
		l.onLoadInit = function(mc: MovieClip): Void {
			// the crop (u0..u1, v0..v1 of the texture) scaled to fill the box, centred
			var iw: Number = mc._width, ih: Number = mc._height;
			var cw: Number = (c.u1 - c.u0) * iw, ch: Number = (c.v1 - c.v0) * ih;
			if (cw <= 0 || ch <= 0) {
				self.Log("cover " + a_look + ": empty crop (" + iw + "x" + ih + ")");
				return;
			}
			mc.setMask(mask);  // (again: loading the image can drop the mask set before)
			var k: Number = Math.max(w / cw, h / ch);
			mc._xscale = mc._yscale = k * 100;
			mc._x = x + (w - cw * k) / 2 - c.u0 * iw * k;
			mc._y = y + (h - ch * k) / 2 - c.v0 * ih * k;
		};
		l.onLoadError = function(mc: MovieClip, err: String): Void { self.Log("cover " + a_look + " " + c.src + ": " + err); };
		loader.addListener(l);
		loader.loadClip(c.src, target);
	}
	function MakeLook(i: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void { self.SetLook(i, i < self.look ? -1 : 1); };
	}
	function RenderImport(): Void
	{
		var self: ExtendedBookMenu = app;
		EbmDraw.Label(app.body, "FILES FOUND", 24, 62, 200, 16, 11, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		var rows: Number = 7;
		for (var i: Number = 0; i < rows && app.listTop + i < app.imports.length; i++) {
			var idx: Number = app.listTop + i;
			var b: MovieClip = app.Button(app.body, 24, 84 + i * 50, 312, 44, "", MakeImportPick(idx), "field");
			if (idx == app.importPick)
				app.SetOn(b, true);
			EbmDraw.Label(b, app.imports[idx].name, 12, 11, 220, 22, 15, ExtendedBookMenu.TEXT, "$EverywhereFont", "left");
			EbmDraw.Label(b, app.imports[idx].size, 230, 13, 70, 20, 13, ExtendedBookMenu.MUTED, "$EverywhereFont", "right");
		}
		var where: TextField = EbmDraw.Label(app.body, "", 24, 440, 312, 50, 12, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		where.wordWrap = true;
		where.multiline = true;
		EbmDraw.SetLabel(where, app.imports.length == 0 ? "No files. Put .txt or .md files in Data\\SKSE\\Plugins\\DynamicBookFramework\\Imports" :
			"From Data\\SKSE\\Plugins\\DynamicBookFramework\\Imports");
		Pager(app.imports.length, rows, 400);
		var addBtn: MovieClip = app.Button(app.body, 24, 500, 152, 52, "Add at the end", function(): Void { self.importReplace = false; self.RenderSide(); }, "field");
		var rep: MovieClip = app.Button(app.body, 184, 500, 152, 52, "Replace all", function(): Void { self.importReplace = true; self.RenderSide(); }, "field");
		app.SetOn(app.importReplace ? rep : addBtn, true);
		app.Button(app.body, 24, 600, 312, 48, "Import", function(): Void {
			if (self.importPick < 0)
				self.Toast("Pick a file first");
			else
				self.Run("import", self.imports[self.importPick].name, self.importReplace);
		}, "primary");
	}
	function MakeImportPick(i: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void {
			self.importPick = i;
			self.RenderSide();
		};
	}
	function RenderExport(): Void
	{
		var self: ExtendedBookMenu = app;
		EbmDraw.Label(app.body, "FORMAT", 24, 62, 200, 16, 11, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		var md: MovieClip = app.Button(app.body, 24, 84, 312, 60, "", function(): Void { self.exportMarkdown = true; self.RenderSide(); }, "field");
		EbmDraw.Label(md, "Markdown (.md)", 14, 8, 280, 22, 15, ExtendedBookMenu.TEXT, "$EverywhereFont", "left");
		EbmDraw.Label(md, "Keeps bold, italic, alignment and pages", 14, 32, 280, 20, 13, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		var txt: MovieClip = app.Button(app.body, 24, 154, 312, 60, "", function(): Void { self.exportMarkdown = false; self.RenderSide(); }, "field");
		EbmDraw.Label(txt, "Text (.txt)", 14, 8, 280, 22, 15, ExtendedBookMenu.TEXT, "$EverywhereFont", "left");
		EbmDraw.Label(txt, "Plain text, every page in order", 14, 32, 280, 20, 13, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		app.SetOn(app.exportMarkdown ? md : txt, true);
		var where: TextField = EbmDraw.Label(app.body, "", 24, 236, 312, 50, 12, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		where.wordWrap = true;
		where.multiline = true;
		EbmDraw.SetLabel(where, "Saved to Data\\SKSE\\Plugins\\DynamicBookFramework\\Exports");
		app.Button(app.body, 24, 600, 312, 48, "Export \"" + app.state.title + "\"", function(): Void { self.Run("export", self.exportMarkdown); }, "primary");
	}

	// --- pickers (the format bar's font, size and colour): in the Write tab, under its content ---------
	var top: Number = 0;  // where the open picker starts

	function RenderPicker(kind: String, y: Number): Void
	{
		var self: ExtendedBookMenu = app;
		top = y;
		app.body.lineStyle(1, 0xFFFFFF, 10);
		app.body.moveTo(24, y);
		app.body.lineTo(336, y);
		EbmDraw.Label(app.body, app.PickerTitle(), 24, y + 12, 250, 18, 12, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		if (kind == "font")
			RenderFonts(y + 44);
		else if (kind == "size")
			RenderSizes(y + 44);
		else
			RenderColorPicker(y + 44);
	}

	function RenderFonts(y: Number): Void
	{
		var fonts: Array = ExtendedBookMenu.FONTS;
		for (var i: Number = 0; i < fonts.length; i++) {
			var b: MovieClip = app.Button(app.body, 24 + (i % 2) * 158, y + Math.floor(i / 2) * 58, 154, 52, "", MakeFont(i), "field");
			if (i == app.fontIndex)
				app.SetOn(b, true);
			// the name in the menu's font; a sample in the font itself, in capitals (some fonts have only those)
			EbmDraw.Label(b, fonts[i][0], 10, 16, 80, 20, 13, ExtendedBookMenu.TEXT, "$EverywhereFont", "left");
			EbmTabs.Sample(b, "ABC", fonts[i][1], fonts[i][2], 76, 8, 70, 36);
		}
	}

	// a sample of a font, scaled to fill its box whatever the font's own size (they differ a lot)
	static function Sample(parent: MovieClip, text: String, font: String, size: Number, x: Number, y: Number, w: Number, h: Number): Void
	{
		var holder: MovieClip = parent.createEmptyMovieClip("sample", 8);
		var tf: TextField = EbmDraw.Label(holder, text, 0, 0, 400, 120, 40, ExtendedBookMenu.MUTED, font, "left");
		tf.autoSize = "left";
		var tw: Number = tf.textWidth, th: Number = tf.textHeight;
		if (tw <= 0 || th <= 0)
			return;
		// the line fitted into the box, times the font's own correction, never wider than the box
		var k: Number = Math.min(Math.min(w / tw, h / th) * (size > 0 ? size : 1), w / tw);
		holder._xscale = holder._yscale = k * 100;
		holder._x = x + w - tw * k - 2 * k;  // right-aligned in the box
		holder._y = y + (h - th * k) / 2 - 2 * k;
	}

	function MakeFont(i: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void { self.ChooseFont(i); };
	}

	function RenderSizes(y: Number): Void
	{
		var self: ExtendedBookMenu = app;
		var sizes: Array = ExtendedBookMenu.SIZES;
		// any size: typed in, then Enter
		EbmDraw.Label(app.body, "ANY SIZE (type, then Enter)", 24, y + 3 * 58 + 6, 200, 16, 11, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		var field: MovieClip = app.Button(app.body, 24, y + 3 * 58 + 26, 312, 42, "", function(): Void {
			self.BeginEdit("size", String(ExtendedBookMenu.SIZES[self.sizeIndex]), function(t: String): Void { self.ChooseSizeValue(Number(t)); }, self.sizeField);
		}, "field");
		app.sizeField = EbmDraw.Label(field, String(sizes[app.sizeIndex]), 14, 9, 280, 26, 17, ExtendedBookMenu.TEXT, "$EverywhereFont", "left");
		for (var i: Number = 0; i < sizes.length; i++) {
			var b: MovieClip = app.Button(app.body, 24 + (i % 4) * 80, y + Math.floor(i / 4) * 58, 72, 52, "", MakeSize(i), "field");
			if (i == app.sizeIndex)
				app.SetOn(b, true);
			EbmDraw.Label(b, String(sizes[i]), 0, 14, 72, 26, 18, ExtendedBookMenu.TEXT, "$EverywhereFont", "center");
		}
	}

	function MakeSize(i: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void { self.ChooseSize(i); };
	}

	// any colour: saturation / brightness in the square, the hue on the bar beside it; the colour is
	// applied when the mouse is let go. Below: the hex code, the last three and a palette.
	var hue: Number = 0;
	var sat: Number = 0;
	var val: Number = 0;
	var square: MovieClip;
	var squareFill: MovieClip;
	var squareMark: MovieClip;
	var hueMark: MovieClip;
	var preview: MovieClip;
	var dragging: String = "";
	static var SQ_W: Number = 264;
	static var SQ_H: Number = 140;
	static var HUE_X: Number = 302;
	static var HUE_W: Number = 34;

	function RenderColorPicker(y: Number): Void
	{
		var me: EbmTabs = this;
		var self: ExtendedBookMenu = app;
		var hsv: Array = EbmTabs.ToHsv(app.color);
		hue = hsv[0];
		sat = hsv[1];
		val = hsv[2];
		var body: MovieClip = app.body;
		var w: Number = EbmTabs.SQ_W, h: Number = EbmTabs.SQ_H;

		// the square: the hue, white to the left, black to the bottom
		square = body.createEmptyMovieClip("square", 20);
		square._x = 24;
		square._y = y;
		// its hit shape on the clip itself (Scaleform ignores a child clip's shape for the clip's own presses)
		square.beginFill(0, 0);
		EbmTabs.Box(square, 0, 0, w, h);
		squareFill = square.createEmptyMovieClip("fill", 1);
		var shades: MovieClip = square.createEmptyMovieClip("shades", 2);
		shades.beginGradientFill("linear", [0xFFFFFF, 0xFFFFFF], [100, 0], [0, 255], { matrixType: "box", x: 0, y: 0, w: w, h: h, r: 0 });
		EbmTabs.Box(shades, 0, 0, w, h);
		shades.beginGradientFill("linear", [0x000000, 0x000000], [0, 100], [0, 255], { matrixType: "box", x: 0, y: 0, w: w, h: h, r: Math.PI / 2 });
		EbmTabs.Box(shades, 0, 0, w, h);
		squareMark = square.createEmptyMovieClip("mark", 3);
		squareMark.lineStyle(2, 0xFFFFFF, 100);
		EbmTabs.Circle(squareMark, 7);
		squareMark.lineStyle(1, 0x000000, 60);
		EbmTabs.Circle(squareMark, 9);

		// the hue bar
		var bar: MovieClip = body.createEmptyMovieClip("hueBar", 21);
		bar._x = EbmTabs.HUE_X;
		bar._y = y;
		bar.beginGradientFill("linear", [0xFF0000, 0xFFFF00, 0x00FF00, 0x00FFFF, 0x0000FF, 0xFF00FF, 0xFF0000], [100, 100, 100, 100, 100, 100, 100],
			[0, 42, 85, 128, 170, 213, 255], { matrixType: "box", x: 0, y: 0, w: EbmTabs.HUE_W, h: h, r: Math.PI / 2 });
		EbmTabs.Box(bar, 0, 0, EbmTabs.HUE_W, h);
		hueMark = bar.createEmptyMovieClip("mark", 2);
		hueMark.lineStyle(2, 0xFFFFFF, 100);
		hueMark.moveTo(-3, 0);
		hueMark.lineTo(EbmTabs.HUE_W + 3, 0);

		// dragging in either: the colour follows the mouse, applied when let go
		square.onPress = function(): Void { me.dragging = "square"; me.Drag(); };
		bar.onPress = function(): Void { me.dragging = "hue"; me.Drag(); };
		square.onRelease = square.onReleaseOutside = bar.onRelease = bar.onReleaseOutside = function(): Void { me.EndDrag(); };
		square.onMouseMove = function(): Void { if (me.dragging != "") me.Drag(); };

		// preview, hex code
		var y2: Number = y + h + 10;
		preview = body.createEmptyMovieClip("preview", 22);
		preview._x = 24;
		preview._y = y2;
		var hexButton: MovieClip = app.Button(body, 76, y2, 260, 42, "", function(): Void {
			self.BeginEdit("hex", self.Hex(self.color), function(t: String): Void {
				var v: Number = parseInt(t, 16);
				if (isNaN(v) || t.length != 6)
					self.Toast("Six hex digits, like 6B4A2B");
				else
					self.UseColor(v);
				self.RenderSide();
			}, self.hexField);
		}, "field");
		app.hexField = EbmDraw.Label(hexButton, "#" + app.Hex(app.color), 14, 9, 230, 26, 17, ExtendedBookMenu.TEXT, "$EverywhereFont", "left");

		// the last three, then the palette
		var y3: Number = y2 + 52;
		for (var r: Number = 0; r < app.recent.length; r++) {
			var rb: MovieClip = app.Button(body, 24 + r * 39, y3, 34, 34, "", MakeColor(app.recent[r]), "field");
			EbmDraw.Swatch(rb, 3, 3, 28, 28, app.recent[r]);
		}
		EbmDraw.Label(body, "LAST USED", 148, y3 + 9, 120, 16, 11, ExtendedBookMenu.MUTED, "$EverywhereFont", "left");
		var palette: Array = ExtendedBookMenu.PALETTE;
		for (var i: Number = 0; i < palette.length; i++) {
			var pb: MovieClip = app.Button(body, 24 + (i % 8) * 39, y3 + 44 + Math.floor(i / 8) * 39, 34, 34, "", MakeColor(palette[i]), "field");
			EbmDraw.Swatch(pb, 3, 3, 28, 28, palette[i]);
		}
		ShowColor();
	}

	function MakeColor(c: Number): Function
	{
		var self: ExtendedBookMenu = app;
		return function(): Void {
			self.UseColor(c);
			self.RenderSide();
		};
	}

	function Drag(): Void
	{
		if (dragging == "square") {
			sat = Math.max(0, Math.min(1, square._xmouse / EbmTabs.SQ_W));
			val = 1 - Math.max(0, Math.min(1, square._ymouse / EbmTabs.SQ_H));
		} else if (dragging == "hue") {
			hue = Math.max(0, Math.min(359.9, square._ymouse / EbmTabs.SQ_H * 360));
		}
		ShowColor();
	}

	function EndDrag(): Void
	{
		if (dragging == "")
			return;
		Drag();
		dragging = "";
		app.UseColor(EbmTabs.ToRgb(hue, sat, val));
		app.RenderSide();  // the hex code and the last colours, updated
	}

	// the square's hue, the marks and the preview, from hue / sat / val
	function ShowColor(): Void
	{
		squareFill.clear();
		squareFill.beginFill(EbmTabs.ToRgb(hue, 1, 1), 100);
		EbmTabs.Box(squareFill, 0, 0, EbmTabs.SQ_W, EbmTabs.SQ_H);
		squareMark._x = sat * EbmTabs.SQ_W;
		squareMark._y = (1 - val) * EbmTabs.SQ_H;
		hueMark._y = hue / 360 * EbmTabs.SQ_H;
		var c: Number = EbmTabs.ToRgb(hue, sat, val);
		preview.clear();
		EbmDraw.Rect(preview, 0, 0, 42, 42, c, 100, 0xFFFFFF, 40, 3);
		if (dragging != "" && app.hexField != undefined)
			EbmDraw.SetLabel(app.hexField, "#" + app.Hex(c));
	}

	static function Box(mc: MovieClip, x: Number, y: Number, w: Number, h: Number): Void
	{
		mc.lineStyle();
		mc.moveTo(x, y);
		mc.lineTo(x + w, y);
		mc.lineTo(x + w, y + h);
		mc.lineTo(x, y + h);
		mc.lineTo(x, y);
		mc.endFill();
	}

	static function Circle(mc: MovieClip, r: Number): Void
	{
		mc.moveTo(r, 0);
		for (var a: Number = 1; a <= 24; a++)
			mc.lineTo(Math.cos(a / 24 * Math.PI * 2) * r, Math.sin(a / 24 * Math.PI * 2) * r);
	}

	// hue 0..360, saturation and value 0..1
	static function ToRgb(h: Number, s: Number, v: Number): Number
	{
		var c: Number = v * s;
		var x: Number = c * (1 - Math.abs((h / 60) % 2 - 1));
		var m: Number = v - c;
		var r: Number = 0, g: Number = 0, b: Number = 0;
		if (h < 60) { r = c; g = x; }
		else if (h < 120) { r = x; g = c; }
		else if (h < 180) { g = c; b = x; }
		else if (h < 240) { g = x; b = c; }
		else if (h < 300) { r = x; b = c; }
		else { r = c; b = x; }
		return (Math.round((r + m) * 255) << 16) | (Math.round((g + m) * 255) << 8) | Math.round((b + m) * 255);
	}

	static function ToHsv(c: Number): Array
	{
		var r: Number = ((c >> 16) & 255) / 255, g: Number = ((c >> 8) & 255) / 255, b: Number = (c & 255) / 255;
		var max: Number = Math.max(r, Math.max(g, b)), min: Number = Math.min(r, Math.min(g, b));
		var d: Number = max - min;
		var h: Number = 0;
		if (d > 0) {
			if (max == r)
				h = 60 * (((g - b) / d) % 6);
			else if (max == g)
				h = 60 * ((b - r) / d + 2);
			else
				h = 60 * ((r - g) / d + 4);
		}
		if (h < 0)
			h += 360;
		return [h, max > 0 ? d / max : 0, max];
	}
}
