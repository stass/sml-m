(* A scoped call in the SSA form and in its slots.  Two outcomes come back in one
   window, so each fault here has one read, moved or collected as the other: the
   checkers must refuse it, whichever pass made it. *)

let at line =
  { Span.file = Source_text.path "test.sml";
    start = { line; column = 1 };
    stop = { line; column = 2 } }

let names, authority = Core_name.program_names ()
let main = Core_name.func names "main" (at 1)
let var name leaf = Core_name.var names name leaf (at 2)

let callback_type =
  Core_type.Function
    (Core_type.function_type ~passes_region:false
       ~parameters:(List.map (fun leaf -> (leaf, Core_type.Local)) Core_ir.view_leaves)
       ~results:[ (Core_type.Integer I32, Core_type.Plain) ])

let device = var "device" (Integer U32)
let callback = var "callback" callback_type
let status = var "status" (Integer U32)
let word = var "word" (Integer U32)
let used = var "used" (Integer I32)
let count = var "count" (Integer I32)

let taken : Device_kind.call =
  {
    kind = "Stream.reader";
    number = 1;
    called =
      {
        operation = "take";
        form = Take_prefix;
        arguments = [];
        results = [];
        errors = [ { case = "Lost"; carries = [ Integer U32 ] } ];
        price = 1;
      };
  }

let place = Place.v (at 3) ~written_in:main ~entered_at:None

let instruction defined computation : Ssa_ir.instruction =
  { defined; operation = Compute computation; place }

let call =
  instruction [ status; word; used ]
    (Core_ir.scoped_call authority ~operation:taken ~need:0 ~device:(Var device) ~arguments:[]
       ~callback:(Var callback))

let block ?(parameters = []) ?(instructions = []) terminator : Ssa_ir.block =
  { parameters; instructions; terminator; place }

let on_status ?(value = 0) lent declined : Ssa_ir.terminator =
  Switch
    { subject = Var status;
      cases =
        [ Value_case
            { value = Integer { integer = U32; value = Exact.of_int value }; target = lent } ];
      default = Some declined }

let as_int =
  instruction [ count ]
    (Convert
       { from = Integer U32; into = Integer I32; misfit = Fault_overflow; operand = Var word })

let entry ?(behind = []) terminator =
  block ~parameters:[ device; callback ] ~instructions:(call :: behind) terminator

let gives operand = block (Return [ operand ])
let refused_with_word = block ~instructions:[ as_int ] (Return [ Var count ])

let program ?(parameters = [ Core_type.Plain; Local ]) blocks : Ssa_ir.program =
  {
    datatypes = [];
    functions =
      [ { name = main; role = Direct; results = [ Integer I32 ];
          marks = { parameter_marks = parameters; result_marks = [ Plain ] };
          region = None; blocks } ];
    objects = [];
    flat_refs = [];
  }

let whole = program [ entry (on_status 1 2); gives (Var used); refused_with_word ]
let ssa_checked = Ssa_check.check Ssa_check.no_captures

let checked () =
  match ssa_checked whole with
  | Ok checked -> checked
  | Error { invariant; what; _ } ->
      Alcotest.failf "%s: %s" (Ssa_check.invariant_name invariant) what

let refused blocks () =
  match ssa_checked (program blocks) with
  | Ok _ -> Alcotest.fail "accepted"
  | Error { invariant; _ } ->
      Alcotest.(check string) "the invariant" "dominance" (Ssa_check.invariant_name invariant)

(* What the callback returned, used where the driver may have declined. *)
let uses =
  [
    ("where the driver declined", [ entry (on_status 1 2); gives (Var used); gives (Var used) ]);
    ( "in the block of the call",
      [ entry
          ~behind:
            [ instruction [ count ]
                (Operation
                   { operation = Arithmetic Add; at = Integer I32; left = Var used; right = Var used })
            ]
          (on_status 1 2);
        gives (Var count); gives (Var count) ] );
    ( "behind another instruction than the call",
      [ entry
          ~behind:
            [ instruction [ count ]
                (Convert
                   { from = Integer U32; into = Integer I32; misfit = Fault_overflow;
                     operand = Var status }) ]
          (on_status 1 2);
        gives (Var used); gives (Var count) ] );
    ("under another status", [ entry (on_status ~value:1 1 2); gives (Var used); refused_with_word ]);
    ("in a block that both outcomes enter", [ entry (on_status 1 1); gives (Var used) ]);
    ("without a test of the status", [ entry (Jump { target = 1; arguments = [] }); gives (Var used) ]);
  ]

(* A length that a loop behind the call reads on every pass is read once, in the
   block of the call and before it. *)
let hoisted () =
  let text = var "text" (Array [ Integer I32 ]) and length = var "length" (Integer I32) in
  let reads = instruction [ length ] (Length (Var text)) in
  let entry =
    block ~parameters:[ device; callback; text ] ~instructions:[ call ] (on_status 1 2)
  in
  let again : Ssa_ir.terminator =
    Switch
      { subject = Var length;
        cases =
          [ Value_case { value = Integer { integer = I32; value = Exact.of_int 0 }; target = 3 } ];
        default = Some 1 }
  in
  let looping =
    program ~parameters:[ Plain; Local; Plain ]
      [ entry; block ~instructions:[ reads ] again; refused_with_word; gives (Var length) ]
  in
  match Result.bind (ssa_checked looping) (Known_lengths.program Reuse_lengths) with
  | Error { invariant; what; _ } ->
      Alcotest.failf "%s: %s" (Ssa_check.invariant_name invariant) what
  | Ok checked ->
      let blocks = (List.hd (Ssa_check.program checked).functions).blocks in
      Alcotest.(check bool) "the length, then the call" true
        ((List.hd blocks).instructions = [ reads; call ])

(* ---- Slots ---- *)

let layout =
  match Layout.program [] with
  | Ok layout -> layout
  | Error _ -> failwith "a layout of no datatype"

let assigned coalescing =
  match
    Slots.program coalescing Compare_and_branch Add_constant Access_in_place layout (checked ())
  with
  | Ok slots -> slots
  | Error refusal -> failwith (Slots.describe refusal)

let slots_hold coalescing () =
  match Slots_check.check layout (checked ()) (assigned coalescing) with
  | Ok _ -> ()
  | Error { invariant; what; _ } ->
      Alcotest.failf "%s: %s" (Slots_check.invariant_name invariant) what

(* The slots that the runtime writes at an opening and at a return, which Slots
   and its checker both take from Select. *)
let comes_back () =
  let results = Select.call_results layout call in
  Alcotest.(check (list int)) "the status, the word and what is returned" [ 0; 2; 1 ]
    (List.map (fun var -> List.assoc var results) call.defined);
  Alcotest.(check int) "the slots of the window" 5 (Select.call_slots layout call)

(* The assignment with its scoped call changed. *)
let changed change ({ functions } : Slots_ir.program) : Slots_ir.program =
  let instruction (instruction : Slots_ir.instruction) =
    match instruction with
    | Scoped_call { record; device; moves; roots; word } ->
        change ~record ~device ~moves ~roots ~word
    | Compute _ | Call _ -> instruction
  in
  let block (block : Slots_ir.block) =
    { block with instructions = List.map instruction block.instructions }
  in
  { functions =
      List.map
        (fun (func : Slots_ir.func) -> { func with blocks = List.map block func.blocks })
        functions }

let slots_refused invariant change () =
  match Slots_check.check layout (checked ()) (changed change (assigned Coalesce)) with
  | Ok _ -> Alcotest.fail "accepted"
  | Error failure ->
      Alcotest.(check string) "the invariant"
        (Slots_check.invariant_name invariant)
        (Slots_check.invariant_name failure.invariant)

let faults =
  [
    ( "a word that is not copied to its slot", Slots_check.Simultaneous,
      fun ~record ~device ~moves ~roots ~word:_ ->
        Slots_ir.Scoped_call { record; device; moves; roots; word = None } );
    ( "a device read from the window", Simultaneous,
      fun ~record ~device:_ ~moves ~roots ~word ->
        Slots_ir.Scoped_call { record; device = record + 1; moves; roots; word } );
    ( "a callback that is not placed", Simultaneous,
      fun ~record ~device ~moves:_ ~roots ~word ->
        Slots_ir.Scoped_call { record; device; moves = []; roots; word } );
    ( "a root that is no reference", Root_maps,
      fun ~record ~device ~moves ~roots ~word ->
        Slots_ir.Scoped_call { record; device; moves; roots = record :: roots; word } );
    ( "a record in the slot of another", Call_window,
      fun ~record ~device ~moves ~roots ~word ->
        Slots_ir.Scoped_call { record = record - 1; device; moves; roots; word } );
  ]

let () =
  let quick name run = Alcotest.test_case name `Quick run in
  Alcotest.run "scoped calls"
    [
      ("the SSA form", [ quick "accepted" (fun () -> ignore (checked () : Ssa_check.t)) ]);
      ( "what the callback returned, used",
        List.map (fun (name, blocks) -> quick name (refused blocks)) uses );
      ( "a length read in a loop", [ quick "stands before the call" hoisted ] );
      ( "slots",
        [ quick "as assigned" (slots_hold Coalesce); quick "without coalescing" (slots_hold Keep_moves);
          quick "where the results come back" comes_back ] );
      ( "slots with a fault",
        List.map (fun (name, invariant, change) -> quick name (slots_refused invariant change)) faults );
    ]
