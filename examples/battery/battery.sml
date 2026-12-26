(* A battery level under Bluetooth's own identifiers. The level is made up:
   it starts full and falls by one each minute. *)

datatype message = Minute

fun drain (level, inbox, percent) =
  case Process.receive inbox of
    Minute =>
      let val p = U8.fromInt (Int.max (0, percent - 1)) in
        ignore (Bluetooth.write (level, Bytes.buildHeap <<p:u8>>));
        drain (level, inbox, U8.toInt p)
      end

fun main ({level : Bluetooth.characteristic}, inbox) =
  ( Process.sendEvery (inbox, Time.fromSeconds 60, Minute)
  ; drain (level, inbox, 100) )
