// Extended Book Menu - the My library tab: books kept outside the save, for every character, and text
// files (.md) brought in or written out.
// Copyright (C) 2026 DEFAU7LT. GPL-3.0-or-later (see LICENSE).
// Its own class (MTASC: at most 32 KB of code per class); app is the interface.

class EbmLibrary
{
	var app: ExtendedBookMenu;
	var data: Object;      // { books: [{ id, title, author, updated }], thisId, linked, newer, auto }
	var pick: Number = -1;
	var files: Boolean = false;  // the Text files side is shown (else Books)
	var armed: String = "";  // Remove: the book a second click removes

	function EbmLibrary(a: ExtendedBookMenu)
	{
		app = a;
		data = { books: [] };
	}

	function Load(): Void
	{
		if (files) {
			app.imports = ExtendedBookMenu.ToArray(app.Call("imports"));
			if (app.importPick >= app.imports.length)
				app.importPick = -1;
		}
		var r: Object = app.Call("library");
		data = r != undefined ? r : { books: [] };
		if (!(data.books instanceof Array))
			data.books = [];
		if (pick >= data.books.length)
			pick = -1;
		armed = "";
	}

	function Books(): Array { return data.books; }

	function Render(): Void
	{
		app.SetOn(app.Button(app.body, 24, 58, 152, 36, "Books", MakeSide(false), "field"), !files);
		app.SetOn(app.Button(app.body, 184, 58, 152, 36, "Text files", MakeSide(true), "field"), files);
		if (files)
			RenderFiles();
		else
			RenderBooks();
	}

	function MakeSide(toFiles: Boolean): Function
	{
		var self: EbmLibrary = this;
		return function(): Void {
			self.files = toFiles;
			self.app.listTop = 0;
			self.Load();
			self.app.RenderSide();
		};
	}

	// text brought in from a .md file, and this book written out as one
	function RenderFiles(): Void
	{
		var a: ExtendedBookMenu = app;
		var body: MovieClip = a.body;
		var T: Number = ExtendedBookMenu.TEXT, M: Number = ExtendedBookMenu.MUTED;
		var rows: Number = 4;
		EbmDraw.Label(body, "BRING TEXT INTO THIS BOOK", 24, 108, 312, 16, 11, M, "$EverywhereFont", "left");
		for (var i: Number = 0; i < rows && a.listTop + i < a.imports.length; i++) {
			var idx: Number = a.listTop + i;
			var b: MovieClip = a.Button(body, 24, 130 + i * 50, 312, 44, "", MakeFilePick(idx), "field");
			if (idx == a.importPick)
				a.SetOn(b, true);
			EbmDraw.Label(b, a.imports[idx].name, 12, 11, 220, 22, 15, T, "$EverywhereFont", "left");
			EbmDraw.Label(b, a.imports[idx].size, 230, 13, 70, 20, 13, M, "$EverywhereFont", "right");
		}
		a.tabs.Pager(a.imports.length, rows, 356);
		var from: TextField = EbmDraw.Label(body, "", 24, 402, 312, 36, 11, M, "$EverywhereFont", "left");
		EbmDraw.Wrap(from);
		EbmDraw.SetLabel(from, (a.imports.length == 0 ? "No files. Put .md files in " : "From ") + "Data\\SKSE\\Plugins\\DynamicBookFramework\\Imports");
		var addBtn: MovieClip = a.Button(body, 24, 442, 152, 44, "Add at the end", function(): Void { a.importReplace = false; a.RenderSide(); }, "field");
		var rep: MovieClip = a.Button(body, 184, 442, 152, 44, "Replace all", function(): Void { a.importReplace = true; a.RenderSide(); }, "field");
		a.SetOn(a.importReplace ? rep : addBtn, true);
		a.Button(body, 24, 494, 312, 44, "Bring in", function(): Void {
			if (a.importPick < 0)
				a.Toast("Pick a file first");
			else
				a.Run("import", a.imports[a.importPick].name, a.importReplace);
		}, "primary");

		body.lineStyle(1, 0xFFFFFF, 10);
		body.moveTo(24, 554);
		body.lineTo(336, 554);
		EbmDraw.Label(body, "SAVE THIS BOOK AS A TEXT FILE", 24, 566, 312, 16, 11, M, "$EverywhereFont", "left");
		a.Button(body, 24, 588, 312, 44, "Save as .md", function(): Void { a.Run("export"); }, "field");
		var note: TextField = EbmDraw.Label(body, "", 24, 640, 312, 52, 11, M, "$EverywhereFont", "left");
		EbmDraw.Wrap(note);
		EbmDraw.SetLabel(note, "Goes to ...\\DynamicBookFramework\\Exports. Files hold plain writing: no colors, crossed out words or sketches. To keep a book exactly as it is, use Books.");
	}

	function MakeFilePick(i: Number): Function
	{
		var a: ExtendedBookMenu = app;
		return function(): Void {
			a.importPick = i;
			a.RenderSide();
		};
	}

	function RenderBooks(): Void
	{
		var self: EbmLibrary = this;
		var body: MovieClip = app.body;
		var T: Number = ExtendedBookMenu.TEXT, M: Number = ExtendedBookMenu.MUTED;

		EbmDraw.Label(body, "THIS BOOK", 24, 108, 200, 16, 11, M, "$EverywhereFont", "left");
		if (data.linked) {
			EbmDraw.Label(body, "In your library", 24, 139, 220, 24, 15, T, "$EverywhereFont", "left");
			app.Button(body, 236, 129, 100, 44, "Unlink", function(): Void { self.Act("libUnlink"); }, "field");
			if (data.newer)
				app.Button(body, 24, 181, 312, 44, "Update from library", function(): Void { self.Act("libUpdate"); }, data.auto ? "field" : "primary");
		} else
			app.Button(body, 24, 130, 312, 48, "Keep this book in my library", function(): Void { self.Act("libKeep"); }, "primary");

		EbmDraw.Label(body, "ALL YOUR BOOKS", 24, 240, 200, 16, 11, M, "$EverywhereFont", "left");
		var books: Array = Books();
		var rows: Number = 5;
		for (var i: Number = 0; i < rows && app.listTop + i < books.length; i++) {
			var idx: Number = app.listTop + i;
			var b: Object = books[idx];
			var row: MovieClip = app.Button(body, 24, 262 + i * 52, 312, 46, "", MakePick(idx), "field");
			if (idx == pick)
				app.SetOn(row, true);
			EbmDraw.Label(row, b.title + (b.id == data.thisId ? "  (this book)" : ""), 12, 4, 288, 22, 15, T, "$EverywhereFont", "left");
			EbmDraw.Label(row, (b.author != "" ? b.author + ", " : "") + b.updated, 12, 25, 288, 18, 12, M, "$EverywhereFont", "left");
		}
		if (books.length == 0) {
			var none: TextField = EbmDraw.Label(body, "", 24, 268, 312, 100, 14, M, "$EverywhereFont", "left");
			EbmDraw.Wrap(none);
			EbmDraw.SetLabel(none, "No books yet. Keep a book here and every character can take a copy, and find it on the shelves of their houses.");
		}
		app.tabs.Pager(books.length, rows, 550);

		app.Button(body, 24, 600, 120, 48, armed != "" ? "Sure?" : "Remove", function(): Void { self.RemovePicked(); }, armed != "" ? "danger" : "field");
		app.Button(body, 152, 600, 184, 48, "Take a copy", function(): Void {
			if (self.pick < 0)
				self.app.Toast("Pick a book first");
			else
				self.app.Run("libCopy", self.Books()[self.pick].id);
		}, "primary");
		var where: TextField = EbmDraw.Label(body, "", 24, 656, 312, 40, 11, M, "$EverywhereFont", "left");
		EbmDraw.Wrap(where);
		EbmDraw.SetLabel(where, "Kept in Documents\\My Games\\Skyrim Special Edition\\ExtendedBookMenu\\Library");
	}

	function MakePick(i: Number): Function
	{
		var self: EbmLibrary = this;
		return function(): Void {
			self.pick = i;
			self.armed = "";
			self.app.RenderSide();
		};
	}

	// a command on the open book, then the list again
	function Act(cmd: String): Void
	{
		app.Run(cmd);
		Load();
		app.RenderSide();
	}

	// the first click asks, the second removes
	function RemovePicked(): Void
	{
		if (pick < 0) {
			app.Toast("Pick a book first");
			return;
		}
		var id: String = Books()[pick].id;
		if (armed != id) {
			armed = id;
			app.Toast("Click again to remove it from the library (your copies stay)");
			app.RenderSide();
			return;
		}
		app.Run("libRemove", id);
		pick = -1;
		Load();
		app.RenderSide();
	}
}
