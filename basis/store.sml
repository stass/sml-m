(* Store: the values that a board keeps without power.  The project file states each of
   them under [store], and a process is handed it as a device.  What is set is the value
   at once, and the board saves it a moment later; the next start has it again, and so
   has a process that starts anew.

   A `number` is an int.  `get v` is what it is now, and `set (v, n)` makes it `n`.
   Until a program sets it, it is the first value that its line states.

   `bytes` are up to as many as the line states, and none until a program writes some.
   `read v` is a copy of them.  `write (v, value)` makes them `value`, whole; `Err
   TooLong`, for more bytes than the line states, changes nothing.  What is right only
   together is one value of bytes, since the board may save between two calls. *)

structure Store = struct
  type number = Store.number
  type bytes = Store.bytes

  datatype error = TooLong

  val get = Store.get
  val set = Store.set

  (* As in Bluetooth, no device declines here: a span is lent only inside the one call
     that each function makes, where nothing of the program's runs.  The region of the
     fill holds the closure, of four words with the three of `value`, and the writer, of
     four: 32 bytes. *)

  fun read v =
    case Store.read (v, Bytes.copyHeap) of
      Ok value => value
    | Err Store.Read.Empty => General.unreachable ()

  fun write (v, value) =
    region r limit 32 in
      case Store.write (v, (fn room => Buffer.buildInto (room, <<value:bytes>>)) at r) of
        Ok () => Ok ()
      | Err (Store.Write.Callback _) => Err TooLong
      | Err Store.Write.Busy => General.unreachable ()
    end
end
