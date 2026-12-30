(* Bit data whose sizes and bounds pass 2^27 bytes, which is 2^30 bits: a pad, a
   static size, a bound, and the places that follow them. *)
val most = 2000000000
val beyond : u64 = 0wxFFFFFFFFFFFFFFFF
fun head (b : bytes) =
  case b of
    <<n:u32, body:bytes(n max 2147483647), rest:bytes>> => Bytes.length body + Bytes.length rest
  | <<n:u16, body:bytes(n max most), _:bytes>> => Bytes.length body
  | <<n:u8, body:bytes(n max beyond)>> => Bytes.length body
  | _ => 0
fun far (b : bytes) =
  case b of
    <<_:pad(1073741816), x:u8, y:u8, _:bytes>> => U8.toInt x + U8.toInt y
  | _ => 1
fun other (b : bytes) =
  case b of
    <<_:bytes(268435455)>> => 7
  | <<_:bytes(200000000), rest:bytes>> => Bytes.length rest
  | <<_:bytes(134217728), x:u16, z:bytes(3), 9:u8, _:bytes>> => U16.toInt x + Bytes.length z
  | <<x:u8, _:bytes(134217727), y:u8, _:bytes>> => U8.toInt x + U8.toInt y
  | _ => 1
fun parsed (b : bytes) =
  parse b with <<_:bytes(134217728), n:u16, _:bytes(n max 1200000000), 7:u8>> of
    Done used => used
  | Need more => more
  | Bad (_, place) => place
fun made (n : int, b : bytes) =
  Bytes.buildHeap <<(U32.fromInt n):u32be, b:bytes(n max 1500000000), _:pad(n max 1073741824), _:pad(n max beyond), 1:u8>>
fun main () = (head (made (4, Bytes.buildHeap <<1:u32>>)), far (made (0, Bytes.buildHeap <<>>)), other (Bytes.buildHeap <<>>), parsed (Bytes.buildHeap <<>>))
