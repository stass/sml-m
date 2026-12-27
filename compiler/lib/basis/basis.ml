(* Basis: the Basis files that Basis_text holds and the declarations of kinds that
   Kinds_text holds, each parsed once, in order.

   Entry points: [declarations], for whoever elaborates a program
   (Infer.program's [basis]), and [kinds]. *)

(* Each file is parsed under its name, "basis/NAME", so a span in Basis
   code, and every fault, stop or refusal reported there, names the Basis
   file rather than reading as a place in the program. *)
let parse (path, text) =
  match Parse.source ~file:(Source_text.owned_path Basis path) text with
  | Ok declarations -> declarations
  | Error error ->
      Internal_error.unlocated
        ("a Basis file does not parse: " ^ Parse.describe error)

let parsed = lazy (List.concat_map parse Basis_text.files)

let read (path, text) =
  match Kind.read ~path text with
  | Ok structure -> structure
  | Error reason -> Internal_error.unlocated ("refused: " ^ reason)

let read_kinds = lazy (List.map read Kinds_text.files)
let kinds () = Lazy.force read_kinds

let declarations () : Infer.basis =
  { own_kinds = List.filter (fun ({ basis; _ } : Kind.structure) -> basis) (kinds ());
    items = Lazy.force parsed }
