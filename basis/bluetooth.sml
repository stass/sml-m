(* Bluetooth: what a board offers to a phone.  A `characteristic` is a value that
   the project file states, which a phone reads and writes as its line lets it; an
   `advertisement` is the data that the board sends to whoever listens.  Both are
   devices: a process is handed them, and `Process.watch` on a characteristic
   tells that a phone has written.

   `read c` is a copy of the value as it stands, whoever wrote it last: no bytes
   where nobody has and the line states no first value.  It takes nothing away, so
   a second `read` has the same bytes or newer ones.  A phone chooses how many bytes
   it writes, up to the most that the line states.

   `write (c, value)` makes `value` the characteristic's, whole, and `advertise (d,
   value)` makes it the advertised data; `Err TooLong`, for more bytes than the line
   states, changes nothing.  `Ok ()` says that the board has the bytes, not that
   anybody has received them.

   `count c` is how many of the phone's writes were stored since the last `count`,
   or since the last process that held `c` ended, or since the app started: a write
   that no process was there to see is counted for the next one.  It is exact below
   a bound of tens of thousands, at which it stays. *)

structure Bluetooth = struct
  type characteristic = Bluetooth.characteristic
  type advertisement = Bluetooth.advertisement

  datatype error = TooLong

  val count = Bluetooth.count

  (* A device declines where its span is lent already.  A span is lent only inside
     the one call of the device that each function here makes, where nothing of the
     program's runs; the call gives it back, or, where the process ends inside the
     call, the device's reset before the next holder.  So no device declines here.

     The region of a fill holds the closure, of four words with the three of
     `value`, and the writer, of four: 32 bytes. *)

  fun read c =
    case Bluetooth.read (c, Bytes.copyHeap) of
      Ok value => value
    | Err Bluetooth.Read.Empty => General.unreachable ()

  fun write (c, value) =
    region r limit 32 in
      case Bluetooth.write (c, (fn room => Buffer.buildInto (room, <<value:bytes>>)) at r) of
        Ok () => Ok ()
      | Err (Bluetooth.Write.Callback _) => Err TooLong
      | Err Bluetooth.Write.Busy => General.unreachable ()
    end

  fun advertise (d, value) =
    region r limit 32 in
      case Bluetooth.advertise (d, (fn room => Buffer.buildInto (room, <<value:bytes>>)) at r) of
        Ok () => Ok ()
      | Err (Bluetooth.Advertise.Callback _) => Err TooLong
      | Err Bluetooth.Advertise.Busy => General.unreachable ()
    end
end
