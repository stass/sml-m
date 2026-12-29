(* The four fonts as a font file has them: for each font a line for each eight rows of each
   of its cells, from the top, a row being the hexadecimal digits of its dots from the left. *)

fun digit n = String.substring ("0123456789ABCDEF", n, 1)

fun lit (Spleen.Font {width, height, dots, ...}, cell, x, y) =
  x < width andalso
  let val column = Bytes.sub (dots, (cell * width + x) * (height div 8) + y div 8) in
    U8.toInt column div List.nth ([1, 2, 4, 8, 16, 32, 64, 128], y mod 8) mod 2 = 1
  end

(* The four dots from x on, dark past the last column. *)
fun four (font, cell, x, y) =
  digit (List.foldl (fn (i, sum) => 2 * sum + (if lit (font, cell, x + i, y) then 1 else 0)) 0 [0, 1, 2, 3])

fun row (font as Spleen.Font {width, ...}, cell, y) =
  String.concat (List.tabulate ((width + 7) div 8 * 2, fn i => four (font, cell, 4 * i, y)))

fun rows (name, font as Spleen.Font {height, ...}, character, cell, y) =
  if y = height then ()
  else
    ( Log.line (String.concatWith " " (name :: character ::
        List.tabulate (8, fn i => row (font, cell, y + i))))
    ; rows (name, font, character, cell, y + 8) )

(* The characters by their code points, of which none here takes more than two bytes. *)
fun codes text =
  let
    fun from i =
      if i = String.size text then []
      else
        let val byte = Char.ord (String.sub (text, i)) in
          if byte < 128 then byte :: from (i + 1)
          else (byte - 192) * 64 + Char.ord (String.sub (text, i + 1)) - 128 :: from (i + 2)
        end
  in
    from 0
  end

fun shown (name, font as Spleen.Font {width, height, first, last, others, dots}) =
  let
    val characters = List.tabulate (last - first + 1, fn i => first + i) @ codes others
    fun each ([], cell) =
          ( rows (name, font, "other", cell, 0)
          ; Log.line (name ^ (if Bytes.length dots = (cell + 1) * width * (height div 8) then " whole" else " torn")) )
      | each (code :: rest, cell) =
          ( rows (name, font, Int.toString code, cell, 0)
          ; each (rest, cell + 1) )
  in
    each (characters, 0)
  end

fun main () =
  ( shown ("small", Spleen.small)
  ; shown ("medium", Spleen.medium)
  ; shown ("large", Spleen.large)
  ; shown ("digits", Spleen.digits) )
