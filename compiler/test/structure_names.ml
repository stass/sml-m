(* structure_names: prints a line for each function, and for each other value that is no
   constructor, which a structure of the Basis, of a kind of device or of a library that
   ships gives to a program: its whole name, as List.map, and behind a space each other one
   that it has, as I32.abs has Int.abs.  They are those that the compiler finds when a
   program names them, so what a signature leaves out is not among them.  A name without a
   structure, such as map, is not printed. *)

let or_fail describe = function Ok value -> value | Error error -> failwith (describe error)

(* STRUCTURES and those within them, each with the whole of its name. *)
let rec all structures =
  List.concat_map
    (fun (path, env) ->
      (path, env) :: all (List.map (fun (name, inner) -> (path ^ "." ^ name, inner)) (Env.structures env)))
    structures

let print_values = function
  | [] -> ()
  | (_, env) :: _ as same ->
      let print name =
        print_endline (String.concat " " (List.map (fun (path, _) -> path ^ "." ^ name) same))
      in
      let constructors = Env.names env Constructors in
      List.iter (fun name -> if not (List.mem name constructors) then print name) (Env.names env Values)

(* Each structure once, whatever number of names it has. *)
let rec print_structures = function
  | [] -> ()
  | (_, env) :: _ as structures ->
      let same, others = List.partition (fun (_, other) -> other == env) structures in
      print_values same;
      print_structures others

(* What a program sees whose project file names every library that ships. *)
let environment () =
  let quoted ({ name; _ } : Libraries.shipped) = Printf.sprintf "%S" name in
  let line =
    Printf.sprintf "libraries = [%s]\n" (String.concat ", " (List.map quoted Shipped_libraries.all))
  in
  let refusal ({ text; _ } : Toml_table.refused) = text in
  let names = or_fail refusal (Library_names.of_library "p" ~path:"p.toml" line) in
  let absent ~path:_ ~limit:_ = Libraries.Absent in
  let libraries = or_fail refusal (Libraries.read absent ~shipped:Shipped_libraries.all names) in
  let closed =
    or_fail Type_error.describe
      (Infer.app ~basis:(Basis.declarations ()) ~kinds:(Basis.kinds ())
         ~libraries:(or_fail Parse.describe (Libraries.declarations libraries))
         ~services:[] ~sounds:[]
         (or_fail Parse.describe (Parse.program ~path:"p.sml" "")))
  in
  closed.environment

let () = print_structures (all (Env.structures (environment ())))
