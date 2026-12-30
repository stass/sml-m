(* The packing of values into the words and layouts of an image. *)

let placed ~writer (field : Image.word_field) value =
  let info = Image.word_field_info field in
  if value < 0 || value lsr info.width <> 0 then
    invalid_arg
      (Printf.sprintf "%s: %s %d does not fit its field" writer info.name value);
  Int32.shift_left (Int32.of_int value) info.shift

let add buffer ~bytes word =
  for i = 0 to bytes - 1 do
    Buffer.add_uint8 buffer
      (Int32.to_int (Int32.logand (Int32.shift_right_logical word (8 * i)) 0xFFl))
  done

let put_wide bytes ~writer ~base (field : Image.field) value =
  let from bit = Int64.shift_right_logical value bit in
  if field.size < 8 && not (Int64.equal (from (8 * field.size)) 0L) then
    invalid_arg
      (Printf.sprintf "%s: %Ld does not fit a %d-byte field" writer value field.size);
  for i = 0 to field.size - 1 do
    Bytes.set_uint8 bytes
      (base + field.offset + i)
      (Int64.to_int (Int64.logand (from (8 * i)) 0xFFL))
  done

let put bytes ~writer ~base field value =
  put_wide bytes ~writer ~base field (Int64.of_int value)

let put_word bytes ~writer ~base (field : Image.field) word =
  if field.size <> 4 then
    invalid_arg (Printf.sprintf "%s: a word in a %d-byte field" writer field.size);
  Bytes.set_int32_le bytes (base + field.offset) word
