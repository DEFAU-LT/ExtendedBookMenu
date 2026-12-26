// Extended Book Menu - drawing helpers (rectangles, labels, icons), used by every part of the interface.
// Copyright (C) 2026 DEFAU7LT. GPL-3.0-or-later (see LICENSE).

class EbmDraw
{
	static var nameCounter: Number = 0;
	static var textScale: Number = 1;  // the text size setting (fTextScale), set before the menu is built
	// icons: polylines in a 24x24 box ("x,y x,y|x,y ...")
	static var ICONS: Object = {
		book: "2,5 7,4 12,6 17,4 22,5 22,19 17,18 12,20 7,18 2,19 2,5|12,6 12,20",
		pen: "4,20 8,20 19,9 15,5 4,16 4,20|14,6 18,10",
		mark: "6,3 18,3 18,21 12,17 6,21 6,3",
		pic: "3,5 21,5 21,19 3,19 3,5|3,16 8,11 12,15 15,12 21,18",
		newbook: "4,4 16,4 20,8 20,20 4,20 4,4|12,9 12,15|9,12 15,12",
		library: "3,20 3,5 7,5 7,20|9,20 9,7 13,7 13,20|15,8 19,7 22,19 18,20 15,8|2,21 22,21",
		brush: "18,3 21,6 12,15 9,12 18,3|9,12 5,14 4,20 10,19 12,15",
		page: "6,2 15,2 20,7 20,22 6,22 6,2|14,2 14,8 20,8",
		clock: "12,3 18,5 21,12 18,19 12,21 6,19 3,12 6,5 12,3|12,7 12,12 15,14",
		pin: "12,21 6,13 6,8 9,4 15,4 18,8 18,13 12,21|12,9 12,10",
		left: "15,5 8,12 15,19",
		right: "9,5 16,12 9,19",
		up: "5,15 12,8 19,15",
		down: "5,9 12,16 19,9",
		alignleft: "4,6 20,6|4,10 14,10|4,14 20,14|4,18 14,18",
		aligncenter: "4,6 20,6|7,10 17,10|4,14 20,14|7,18 17,18",
		alignright: "4,6 20,6|10,10 20,10|4,14 20,14|10,18 20,18",
		alignjustify: "4,6 20,6|4,10 20,10|4,14 20,14|4,18 20,18",
		vcenter: "4,3 20,3|4,21 20,21|7,10 17,10|7,14 17,14",
		pagebreak: "6,3 6,9 18,9 18,3|6,21 6,15 18,15 18,21|3,12 5,12|8,12 11,12|13,12 16,12|19,12 21,12",
		undo: "9,7 4,11 9,15|4,11 15,11 19,14 19,18",
		redo: "15,7 20,11 15,15|20,11 9,11 5,14 5,18",
		x: "6,6 18,18|18,6 6,18"
	};
	// --- drawing helpers --------------------------------------------------------------------------
	static function Rect(mc: MovieClip, x: Number, y: Number, w: Number, h: Number, fill: Number, alpha: Number, line: Number, lineAlpha: Number, r: Number): Void
	{
		if (line != undefined)
			mc.lineStyle(1, line, lineAlpha);
		else
			mc.lineStyle();
		mc.beginFill(fill, alpha);
		if (r == undefined || r <= 0) {
			mc.moveTo(x, y);
			mc.lineTo(x + w, y);
			mc.lineTo(x + w, y + h);
			mc.lineTo(x, y + h);
			mc.lineTo(x, y);
		} else {
			mc.moveTo(x + r, y);
			mc.lineTo(x + w - r, y);
			mc.curveTo(x + w, y, x + w, y + r);
			mc.lineTo(x + w, y + h - r);
			mc.curveTo(x + w, y + h, x + w - r, y + h);
			mc.lineTo(x + r, y + h);
			mc.curveTo(x, y + h, x, y + h - r);
			mc.lineTo(x, y + r);
			mc.curveTo(x, y, x + r, y);
		}
		mc.endFill();
	}
	// left to right: a_alpha fading to 0 (the selected / hovered row)
	static function FadeRect(mc: MovieClip, x: Number, y: Number, w: Number, h: Number, alpha: Number): Void
	{
		mc.lineStyle();
		var m: Object = { matrixType: "box", x: x, y: y, w: w, h: h, r: 0 };
		mc.beginGradientFill("linear", [0xFFFFFF, 0xFFFFFF], [alpha, 0], [0, 255], m);
		mc.moveTo(x, y);
		mc.lineTo(x + w, y);
		mc.lineTo(x + w, y + h);
		mc.lineTo(x, y + h);
		mc.lineTo(x, y);
		mc.endFill();
	}
	static function Label(mc: MovieClip, text: String, x: Number, y: Number, w: Number, h: Number, size: Number, color: Number, font: String, align: String): TextField
	{
		// the text size setting: bigger letters, the field grown round its middle in height only: its width
		// stays the room the layout gives it, and a line too long for it is made smaller to fit (Fit)
		var k: Number = EbmDraw.textScale;
		if (k != 1) {
			var dh: Number = size * (k - 1) * 1.3;
			y -= dh / 2;
			h += dh;
			size = Math.round(size * k);
		}
		var name: String = "t" + (nameCounter++);
		mc.createTextField(name, mc.getNextHighestDepth(), x, y, w, h);
		var tf: TextField = mc[name];
		tf.embedFonts = true;
		tf.selectable = false;
		tf.multiline = false;
		tf.wordWrap = false;
		var f: TextFormat = new TextFormat();
		f.font = font != undefined ? font : "$EverywhereFont";
		f.size = size;
		f.color = color;
		f.align = align != undefined ? align : "left";
		tf.setNewTextFormat(f);
		tf["fullSize"] = size;
		tf.text = text != undefined ? text : "";
		EbmDraw.Fit(tf);
		return tf;
	}
	static function SetLabel(tf: TextField, text: String): Void
	{
		var f: TextFormat = tf.getNewTextFormat();
		if (tf["fullSize"] != undefined)
			f.size = tf["fullSize"];
		tf.setNewTextFormat(f);
		tf.text = text != undefined ? text : "";
		tf.setTextFormat(f);
		EbmDraw.Fit(tf);
	}
	// a field made to wrap: back to its full size (Fit shrank it as one line), its lines wrapping inside its width
	static function Wrap(tf: TextField): Void
	{
		tf.wordWrap = true;
		tf.multiline = true;
		if (tf["fullSize"] != undefined) {
			var f: TextFormat = tf.getTextFormat();
			f.size = tf["fullSize"];
			tf.setTextFormat(f);
			tf.setNewTextFormat(f);
		}
	}
	// a line wider than its field: smaller letters until it fits (never past its room in the layout);
	// wrapping text instead wraps inside the same width (call again after turning wordWrap on)
	static function Fit(tf: TextField): Void
	{
		if (tf.wordWrap || tf.text == "")
			return;
		var f: TextFormat = tf.getTextFormat();
		var s: Number = Number(f.size);
		while (s > 8 && tf.textWidth > tf._width - 4) {
			s--;
			f.size = s;
			tf.setTextFormat(f);
			tf.setNewTextFormat(f);
		}
	}
	// drawn on a child clip of mc ("ic", above a button's background clip, which would hide it)
	static function Icon(target: MovieClip, name: String, x: Number, y: Number, size: Number, color: Number): Void
	{
		var mc: MovieClip = target["ic"];
		if (mc == undefined)
			mc = target.createEmptyMovieClip("ic", 9000);
		var s: Number = size / 24;
		mc.lineStyle(1.6, color, 100);
		var parts: Array = String(ICONS[name] != undefined ? ICONS[name] : name).split("|");  // a name, or the polylines themselves (add-on tabs)
		for (var i: Number = 0; i < parts.length; i++) {
			var pts: Array = String(parts[i]).split(" ");
			for (var j: Number = 0; j < pts.length; j++) {
				var xy: Array = String(pts[j]).split(",");
				var px: Number = x + Number(xy[0]) * s, py: Number = y + Number(xy[1]) * s;
				if (j == 0)
					mc.moveTo(px, py);
				else
					mc.lineTo(px, py);
			}
		}
	}
	static function Swatch(b: MovieClip, x: Number, y: Number, w: Number, h: Number, c: Number): Void
	{
		var s: MovieClip = b.createEmptyMovieClip("swatch", 5);
		Rect(s, x, y, w, h, c, 100, 0xFFFFFF, 30, 2);
	}
}
