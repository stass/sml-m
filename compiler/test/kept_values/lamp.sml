datatype message = Changed

fun shine (strip, color, saved, inbox) =
  case Process.receive inbox of
    Changed =>
      let val value = Bluetooth.read color
      in ( case value of
             <<c:u24>> => ( Strip.fill (strip, c)
                          ; ignore (Store.write (saved, value)) )
           | _ => () )       (* no color: nothing shown, nothing kept *)
       ; shine (strip, color, saved, inbox)
      end

fun main ({strip : ColorLed.strip, color : Bluetooth.characteristic,
           saved : Store.bytes}, inbox) =
  ( case Store.read saved of
      <<c:u24>> => Strip.fill (strip, c)
    | _ => ()                (* nothing kept yet: stay dark *)
  ; Process.watch (color, inbox, Changed)
  ; shine (strip, color, saved, inbox) )
