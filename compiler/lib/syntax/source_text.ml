(* Literal contents and source paths behind abstract types.  All are
   bytes; the types keep them from output except through the escaping
   below. *)

type t = string

let of_utf_8 bytes = if String.is_valid_utf_8 bytes then Some bytes else None

let escaped text =
  let buffer = Buffer.create (String.length text) in
  let add byte =
    match byte with
    | '"' -> Buffer.add_string buffer "\\\""
    | '\\' -> Buffer.add_string buffer "\\\\"
    | ' ' .. '~' -> Buffer.add_char buffer byte
    | _ -> Buffer.add_string buffer (Printf.sprintf "\\%03d" (Char.code byte))
  in
  String.iter add text;
  Buffer.contents buffer

type character = char

let character byte = byte

let escaped_character byte = escaped (String.make 1 byte)

let compare = String.compare

let length = String.length

let byte text index = Char.code text.[index]

let compare_character = Char.compare

let ordinal = Char.code

let of_ordinal n = if 0 <= n && n <= 255 then Some (Char.chr n) else None

type library_place = Project | Shipped
type owner = Program | Basis | Library of library_place

(* A name after the mark of its owner, a byte below [marks].  The path of a
   program has its mark only where its name begins with such a byte, so that every
   string is the path of one file. *)
type path = string

let marks = '\004'
let is_marked p = p <> "" && p.[0] < marks

let mark = function
  | Program -> "\000"
  | Basis -> "\001"
  | Library Project -> "\002"
  | Library Shipped -> "\003"

let owned_path owner name =
  match owner with
  | Program when not (is_marked name) -> name
  | Program | Basis | Library _ -> mark owner ^ name

let path name = owned_path Program name

let owner p =
  if not (is_marked p) then Program
  else
    match p.[0] with
    | '\001' -> Basis
    | '\002' -> Library Project
    | '\003' -> Library Shipped
    | _ -> Program

let name p = if is_marked p then String.sub p 1 (String.length p - 1) else p
let carried p = p
let of_carried p = p
let escaped_path p = escaped (name p)
let equal_path = String.equal

let compare_path a b =
  match String.compare (name a) (name b) with 0 -> String.compare a b | order -> order
