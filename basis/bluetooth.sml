(* Bluetooth: what a board offers to a phone.  A `characteristic` is a value that
   the project file states, which a phone reads and writes as its line lets it; an
   `advertisement` is the data that the board sends to whoever listens.  Both are
   devices: a process is handed them, and `Process.watch` on a characteristic
   tells that a phone has written.

   `count c` is how many of the phone's writes were stored since the last `count`,
   or since the last process that held `c` ended, or since the app started: a write
   that no process was there to see is counted for the next one.  It is exact below
   a bound of tens of thousands, at which it stays. *)

structure Bluetooth = struct
  type characteristic = Bluetooth.characteristic
  type advertisement = Bluetooth.advertisement

  val count = Bluetooth.count
end
