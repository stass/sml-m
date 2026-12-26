(* A value that a phone and the program both write, and advertised data.  The
   values that the phone wrote are kept to the end, each a copy of its own, while
   the later ones come; then what the program writes is what it reads, and more
   bytes than a line states change nothing. *)

datatype msg = Written

fun wrong (_ : string) = General.unreachable ()

fun ok (Ok ()) = ()
  | ok (Err Bluetooth.TooLong) = wrong "bytes that fit are refused"

fun tooLong (Ok ()) = wrong "bytes that do not fit are taken"
  | tooLong (Err Bluetooth.TooLong) = ()

fun holds (value, expected) =
  if Bytes.equal (Bluetooth.read value, expected) then () else wrong "another value"

(* The value as each of the next messages finds it, the latest first. *)
fun gather (_, _, 0, found) = found
  | gather (value, self : msg Process.mailbox, left, found) =
      case Process.receive self of
        Written => gather (value, self, left - 1, Bluetooth.read value :: found)

fun kept found =
  case List.map Bytes.length found of
    [3, 1, 0, 3] => ()
  | _ => wrong "the lengths of the phone's values"

fun main ({value : Bluetooth.characteristic, data : Bluetooth.advertisement}, self) =
  let
    val () = holds (value, Bytes.buildHeap <<7:u8>>)
    val _ = Process.watch (value, self, Written)
    val found = gather (value, self, 4, [])
    val three = Bytes.buildHeap <<1:u8, 2:u8, 3:u8>>
    val four = Bytes.buildHeap <<1:u32>>
    val none = Bytes.buildHeap <<>>
  in
    kept found;
    if Bluetooth.count value = 5 andalso Bluetooth.count value = 0 then ()
    else wrong "the count of the phone's writes";
    ok (Bluetooth.write (value, three));
    holds (value, three);
    tooLong (Bluetooth.write (value, four));
    holds (value, three);
    ok (Bluetooth.write (value, none));
    holds (value, none);
    ok (Bluetooth.advertise (data, three));
    tooLong (Bluetooth.advertise (data, four));
    ok (Bluetooth.advertise (data, none));
    kept found
  end
