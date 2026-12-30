(* Numbers at the ends of 31, 32 and 64 bits: as cases, bounds, masks and constants. *)
fun pick (n : int) =
  case n of
    1073741823 => 1 | 1073741824 => 2 | 2147483647 => 3 | ~2147483648 => 4 | ~1073741824 => 5 | ~1073741825 => 6
  | ~1 => 7 | 255 => 8 | 254 => 9 | 65535 => 10 | 65536 => 11 | _ => 0
fun picku (n : u32) =
  case n of
    0wxFFFFFFFF => 1 | 0wx80000000 => 2 | 0wx7FFFFFFF => 3 | 0wx40000000 => 4 | 0wx3FFFFFFF => 5 | _ => 0
fun pickw (n : u64) =
  case n of
    0wxFFFFFFFFFFFFFFFF => 1 | 0wx8000000000000000 => 2 | 0wx7FFFFFFFFFFFFFFF => 3 | 0wx100000000 => 4
  | 0wxFFFFFFFF => 5 | 0wx40000000 => 6 | _ => 0
fun masks (n : u32) =
  U32.andb (n, 0wxFFFFFFFF) + U32.andb (n, 0wx7FFFFFFF) + U32.andb (n, 0wx3FFFFFFF) + U32.andb (n, 0wxC0000000)
  + U32.orb (n, 0wx80000000) + U32.xorb (n, 0wx40000001) + U32.andb (n, 0wx80000000)
fun wide (n : u64) =
  U64.andb (n, 0wxFFFFFFFF00000000) + U64.orb (n, 0wx4000000000000000) + U64.xorb (n, 0wx00000000FFFFFFFF)
  + U64.andb (n, 0wx3FFFFFFFFFFFFFFF) * 0wx9E3779B97F4A7C15
fun signed (n : i64) = n + 4611686018427387904 - 9223372036854775807 + ~9223372036854775808
fun steps (n : int) =
  (if n < 1073741824 then 1 else 0) + (if n > ~1073741825 then 2 else 0) + (if n < 2147483647 then 4 else 0)
  + (if n >= ~2147483648 then 8 else 0) + (if 1073741823 < n then 16 else 0)
val table = vector [1073741824, ~1073741825, 2147483647, ~2147483648, 0, ~1]
val words : u32 vector = vector [0wxFFFFFFFF, 0wx80000000, 0wx40000000]
val floats = vector [1.0E30, ~3.5, 1.0E~40, 16777217.0]
fun main () =
  (pick (Vector.sub (table, 1)), picku (Vector.sub (words, 1)), pickw 0wx100000000, masks 0wxDEADBEEF, wide 0wxDEADBEEFCAFEF00D,
   signed 1, steps 1073741824, Vector.sub (floats, 2))
