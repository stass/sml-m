(* Driver: one program from its source text to the two sections of its
   image.

   The stages, in order: the Basis and the source are typed as one closed
   program (Parse, Basis, Infer); its matches are checked (Match_check),
   the one way to the evaluator's write-back of the top-level values
   (Write_back); monomorphization from the entry (Mono); the types of the
   messages it sends (App_messages); lowering (Lower),
   validated (Core_check), and on the lowered program the locality rules
   (Locality_check), the limits of a call (Call_limits) and the effect
   annotations (Effect_summary), before any optimization; calls through
   known closures made direct (Known_closures), from the closure
   identities the validated program carries, arity raising
   (Arity_raising), which validates its output, the functions nothing
   reaches dropped and copies of small functions made for the calls
   Inlining chooses, validated, the copies off among the compiler's
   choices, and match compilation (Match_compile), validated; SSA
   construction (Ssa_build),
   validated (Ssa_check), its closures held to the captures the locality
   check read, and switch folding (Switch_folding), the refs that never
   leave their function made values (Local_refs), the work that the
   ranges of integers make needless left out (Known_ranges), the values the
   program has already used again (Value_numbering), the objects built of
   constants alone held in the image (Constant_objects), the refs that live only in
   their object stored flat in it (Flat_refs), what refs hold followed over
   joins and loops (Forwarding) and the moving of work to the
   paths that need it (Sinking), each of which takes
   the verdict before it and validates its own output; slot assignment
   (Slots), validated (Slots_check); emission (Emit); and the
   sections (Code_sections).  A self tail call is built as a jump to the
   function's entry and a match compiled by the column heuristic, the
   compiler's choices; the other settings are tests' off switches.

   Where functions are given as code (Mono), the program as written is made and
   put to every check of a core program first; then a second core program is
   made with its functions as code, put to the same checks, and sent through
   the rest.  Where a stage refuses it, or refuses the copies Inlining makes,
   the program as written is built with every call kept, and then with further
   choices given up in turn ([in_order]).  How a
   switch searches its keys is the caller's [search]: the command line
   passes the compiler's choice, the differential test both.

   A stage that refuses the program stops with [Refused] and its
   diagnostics, one line each: one for each refusal of Match_check, which
   reports every match the program gets wrong, one for each finding of the
   locality check, one for each message operation whose type no message has,
   and one from any other stage, which stops at the first
   problem.  A validator that refuses a
   stage's output, or the compiler's internal-error funnel
   (Internal_error), stops with
   [Internal]: the program may be correct, the compiler is not.  [program]
   and [listing] catch both, through the module's one exit [caught].
   Each stage's describe function writes the text; one that leaves out
   its span gets it here, first, as every diagnostic starts.

   Entry points: [program]; [sections] and [listing] of what it built.
   Caller: Cli (smlmc build). *)

type refused = Toml_table.refused = { text : string; place : Span.t option }

type refusal = Refused of refused list | Internal of string

let texts refused = List.map (fun { text; place = _ } -> text) refused

exception Stopped of refusal

let max_path_bytes = 4096

type options = {
  search : Emit.switch_search;
  order : Emit.block_order;
  jumps : Emit.jumps;
  merging : Emit.merging;
  fields : Emit.field_steps;
  field_sums : Emit.field_additions;
  move_pairs : Emit.move_steps;
  counts : Emit.counted_branches;
  arity : Arity_raising.switch;
  value_calls : Known_closures.calls;
  refs : Local_refs.switch;
  switches : Switch_folding.switch;
  lengths : Known_lengths.switch;
  ranges : Known_ranges.switch;
  addresses : Known_ranges.addresses;
  objects : Separate_objects.switch;
  repeats : Value_numbering.switch;
  constructions : Constant_objects.switch;
  sinking : Sinking.switch;
  flat_refs : Flat_refs.switch;
  forwarding : Forwarding.switch;
  loop_tests : Held_bounds.switch;
  loop_constants : Loop_constants.switch;
  coalescing : Slots.coalescing;
  bit_tests : Match_compile.bit_tests;
  closures : Mono.switch;
  branches : Slots_ir.branches;
  additions : Slots.additions;
  elements : Slots.elements;
  calls : Inlining.switch;
  first_tests : Inlining.first_tests;
}

let chosen =
  {
    search = Search_tree;
    order = Tests_last;
    jumps = Jump_past_jumps;
    merging = Merge_equal;
    fields = Fields_together;
    field_sums = Add_in_place;
    move_pairs = Moves_together;
    counts = Count_and_branch;
    arity = Raise;
    value_calls = All;
    refs = Hold_values;
    switches = Fold;
    lengths = Reuse_lengths;
    ranges = Use_ranges;
    addresses = Constants_in_steps;
    objects = Tell_apart;
    repeats = Reuse_values;
    constructions = Hold_in_image;
    sinking = Sink;
    flat_refs = Store_flat;
    forwarding = Follow_paths;
    loop_tests = Hold_bounds;
    loop_constants = Load_before_loops;
    coalescing = Coalesce;
    bit_tests = Shared;
    closures = Give_code Mono.chosen_figures;
    branches = Compare_and_branch;
    additions = Add_constant;
    elements = Access_in_place;
    calls = Copy_calls Inlining.chosen_figures;
    first_tests = Test_at_call Inlining.chosen_figures;
  }

let refuse_each refused = raise (Stopped (Refused refused))

(* The program takes more than a build may.  It says nothing of the build that
   was tried, as a stage's own refusal does, so [unless_refused] lets this pass. *)
exception Out_of_work of refused list

let without_place text = { text; place = None }

let refuse text = refuse_each [ without_place text ]

let internal text = raise (Stopped (Internal text))

let at span text = Span.describe span ^ ": " ^ text

let refused_at (span : Span.t) text = { text = at span text; place = Some span }

let refuse_at span text = refuse_each [ refused_at span text ]

let parsed ~path text =
  if String.length path > max_path_bytes then
    refuse
      (Printf.sprintf "the source path is longer than %d bytes" max_path_bytes)
  else
    match Parse.program ~path text with
    | Ok program -> program
    | Error error -> refuse_each [ { text = Parse.describe error; place = Some error.span } ]

(* A structure that is not bound and is a library's is refused with the line that
   brings it. *)
let typed ~libraries (answer : (Infer.closed, Type_error.t) result) =
  match answer with
  | Ok closed -> closed
  | Error error ->
      let line_to_add structure =
        match Libraries.line_for libraries error.span.file structure with
        | Some line -> Some line
        | None -> Sound_table.line_for libraries error.span.file structure
      in
      refuse_each
        [ { text = Type_error.describe_with ~line_to_add error; place = Some error.span } ]

(* What a judge says of the project file, a refusal at the place it names. *)
let placed judge =
  match Toml_table.judged judge with Ok answer -> answer | Error refused -> refuse_each [ refused ]

(* Why the entry that [stated] names, or that its table leaves out, is no entry
   of a process class, if so. *)
let entry_refusal ~libraries ~untaken_line (closed : Infer.closed) (stated : Manifest.process_class) =
  let described text =
    Printf.sprintf "process class %s: its entry %s %s" stated.name
      (Process_entry.spelled stated.entry) text
  in
  let is_stated = Toml_table.states stated.table "entry" in
  let how_to_see_it =
    match stated.entry.qualifiers with
    | outer :: _ when Option.is_none (Env.find_structure closed.environment [ outer ]) ->
        Libraries.line_for_program libraries outer
        |> Option.fold ~none:"" ~some:(( ^ ) "; ")
    | _ :: _ | [] -> ""
  in
  let absent ~found ~where_stated =
    if is_stated then Some (without_place (described where_stated))
    else
      match
        Toml_table.judged (fun () ->
            Toml_table.refuse_without stated.table "entry"
              ~line:"entry = \"NAME\", the function that the process starts at"
              "so the entry is main, and %s" found)
      with
      | Ok no_text -> no_text
      | Error refused -> Some refused
  in
  let refused ~curried (var : Value_var.t) ty =
    let handed : Entry_refusal.handed =
      if stated.start = 0 then By_a_spawn
      else if untaken_line || Process_entry.asks_for_devices ty then Devices
      else Nothing
    in
    let text = Entry_refusal.text ~handed ~curried ~name:stated.entry.name ty in
    Some
      (refused_at (Value_var.span var)
         (if is_stated then described text else "main, where the program starts, " ^ text))
  in
  let found = Process_entry.find closed.environment closed.typed stated.entry in
  match (if stated.start = 0 then Spawns.entry closed found else found) with
  | Ok { form = Process { devices = _ :: _ as devices; message = _; argument = _ }; _ } ->
      let count = List.length devices in
      if count > Image.greatest_needs then
        Some
          (without_place
             (described
                (Printf.sprintf "takes %d devices, and a process has at most %d" count
                   Image.greatest_needs)))
      else if stated.start <> 1 || stated.slots <> 1 then
        Some
          (without_place
             (described
                "takes devices, which one process holds at a time, so the class states start = 1 \
                 and slots = 1"))
      else None
  | Ok { form = Process { devices = []; message = _; argument = _ } | Unit_function; _ } -> None
  | Ok { form = Spawned_process _; _ } when stated.start = 0 -> None
  | Ok { form = Curried; var; ty } -> refused ~curried:true var ty
  | Ok { form = Spawned_process _ | Other_type; var; ty } | Error (Polymorphic { var; ty }) ->
      refused ~curried:false var ty
  | Error Unbound when is_stated || not (Toml_table.is_absent stated.table) ->
      absent ~where_stated:("names no value" ^ how_to_see_it)
        ~found:"the program has no function main"
  | Error Unbound ->
      let name = stated.entry.name in
      let near = (Near_name.nearest ~name (Env.names closed.environment Values)).names in
      let instead =
        match near with
        | [] -> ""
        | _ :: _ -> ", but has " ^ Prose.joined ~last:"and" near
      in
      let handed : Entry_refusal.handed = if untaken_line then Devices else Nothing in
      Some
        (without_place
           (Printf.sprintf
              "the program has no function %s, where it starts%s: %s; another function is named in \
               the project file, as entry = \"NAME\" under [[process]]"
              name instead
              (Entry_refusal.forms handed name)))
  | Error Not_function ->
      let where_stated = "is not a function that a top-level fun declares" in
      absent ~where_stated ~found:("main " ^ where_stated)

(* A class with one started process has a service, and services are numbered
   through these classes in the manifest's order. *)
let service_of (stated : Manifest.process_class) : Infer.service option =
  if stated.start = 1 then Some { class_name = stated.name; entry = stated.entry } else None

(* Whether the project file has a line for a device that no process which starts with
   the app asks for, by a field of its entry, be that an entry or refused. *)
let has_untaken_line (closed : Infer.closed) (manifest : Manifest.t) =
  let asked_for (stated : Manifest.process_class) =
    match Process_entry.find closed.environment closed.typed stated.entry with
    | (Ok { ty; _ } | Error (Polymorphic { ty; _ })) when stated.start > 0 ->
        Process_entry.fields ty
    | Ok _ | Error (Polymorphic _ | Unbound | Not_function) -> []
  in
  let asked_for = List.concat_map asked_for manifest.classes in
  List.exists (fun field -> not (List.mem field asked_for)) (Device_table.fields manifest.devices)

let typed_app ~kinds ~libraries ~sounds (manifest : Manifest.t) program =
  if not (Libraries.is_of libraries manifest.libraries) then
    internal "the libraries of a build are not those that its project file names";
  let names = List.map (fun ({ name; _ } : Recorded_sounds.t) -> name) sounds in
  if not (List.equal String.equal names (Sound_table.names manifest.sounds)) then
    internal "the sounds of a build are not those that its project file names";
  let classes = manifest.classes in
  let declared =
    match Libraries.declarations libraries with
    | Ok declared -> declared
    | Error error -> refuse_each [ { text = Parse.describe error; place = Some error.span } ]
  in
  let closed =
    typed ~libraries
      (Infer.app ~basis:(Basis.declarations ()) ~kinds ~libraries:declared
         ~services:(List.filter_map service_of classes)
         ~sounds
         program)
  in
  match
    List.map without_place (Spawns.refusals manifest closed)
    @ List.filter_map
        (entry_refusal ~libraries ~untaken_line:(has_untaken_line closed manifest) closed)
        classes with
  | [] -> closed
  | refusals -> refuse_each refusals

let checked closed =
  match Match_check.closed closed with
  | Ok checked -> checked
  | Error errors -> refuse_each
        (List.map
           (fun (error : Match_check.error) ->
             { text = Match_check.describe error; place = Some error.span })
           errors)

(* The program written back. *)
let written checked =
  match Write_back.program checked with
  | Ok written -> written
  | Error stopped -> refuse (Eval.describe_stop stopped)

(* The messages the program sends, with their descriptors, checked under the
   app's limit, as are those of each entry's mailbox and the argument of each
   spawned class.  [class_names] gives the
   process class of each entry, in order, and [on_limit] what a refusal adds
   where another limit could admit the type. *)
let sendable ~message_limit ~on_limit ~class_names mono =
  match App_messages.check mono ~limit:message_limit with
  | Ok messages -> messages
  | Error refusals ->
      refuse_each
        (List.map
           (fun (refusal : App_messages.refusal) ->
             let text = App_messages.describe refusal ^ on_limit refusal.error.refusal in
             let of_class entry what =
               let owner =
                 match List.nth_opt class_names entry with
                 | Some name -> "process class " ^ name
                 | None -> "the entry"
               in
               Printf.sprintf "%s: %s: %s" owner what text
             in
             refused_at refusal.error.span
               (match refusal.met with
               | Operation | Registration | Watch _ -> text
               | Mailbox { entry } -> of_class entry "the messages of its mailbox"
               | Argument { entry } ->
                   of_class entry "the argument of its processes"
                   ^ (match refusal.error.refusal with
                     | Holds { part; place = _ } when part = Device ->
                         "; or let the process start with the app, with start = 1 and slots = 1 \
                          in its class, and take its devices in a record of nothing else"
                     | Holds _ | Too_many_slots _ | Too_many_objects _ | Too_many_words _
                     | Beyond_limit _ ->
                         "")))
           refusals)

(* The instances of a program, or the refusal to make them. *)
let settled : (Mono.t, Mono.error) result -> Mono.t = function
  | Ok mono -> mono
  | Error (Entry _ as error) -> refuse (Mono.describe_error error)
  | Error (Too_large { declared_at; _ } as error) ->
      refuse_at declared_at (Mono.describe_error error)
  | Error (Walk walk as error) ->
      refuse_at walk.span (Mono.describe_error error)

let validated (verdict : (Core_check.t, Core_check.failure) result) =
  match verdict with
  | Ok checked -> checked
  | Error failure ->
      internal
        (at failure.span
           ("Core_check: "
           ^ Core_check.invariant_name failure.invariant
           ^ ": " ^ failure.what))

(* The locality rules checked on the validated core program: the verdict's
   token, or a refusal with a diagnostic for each finding. *)
let locality_checked layout checked =
  match Locality_check.verdict layout checked with
  | Ok accepted -> accepted
  | Error (facts, findings) ->
      refuse_each
        (List.map
           (fun (span, text) -> refused_at span text)
           (Locality_diagnostic.diagnostics facts findings))
  | exception Invalid_argument what -> Internal_error.unlocated what

(* Refuses, in [checked], the core program the locality rules accepted, each
   violation of an annotation, at the annotation, and each function that may
   be the callback of a scoped call and waits, at the function, with its path.  The check runs before every optimization,
   so no optimization or off switch of one changes its verdict; no later
   stage gives a function an effect its summary lacks, so the verdict
   holds for the emitted code. *)
let effects_held layout checked =
  match Effect_summary.check layout checked with
  | [] -> ()
  | violations ->
      refuse_each
        (List.map
           (fun (violation : Effect_summary.violation) ->
             refused_at (Effect_summary.place violation) (Effect_summary.describe violation))
           violations)

(* The shapes of the objects of [checked] and of its messages. *)
let shapes_of layout descriptors checked =
  match
    Layout.shapes layout ~messages:(Schema_entries.vectors descriptors) checked
  with
  | Ok shapes -> shapes
  | Error too_large ->
      refuse_at too_large.span (Layout.describe_too_large_object too_large)

(* The core program the locality rules accepted, after its verdicts on the
   limits of a call, on the effect annotations and on the sizes of its
   objects, which no later stage changes. *)
let lowered authority expansion ~services messages mono =
  let needs =
    List.concat_map
      (List.map (fun ({ kind; _ } : Process_entry.device) -> kind))
      (Mono.needs mono)
  in
  let descriptors = App_messages.descriptors messages in
  match Lower.program ~processes:{ messages = Some messages; services; needs } authority expansion mono with
  | Error error -> refuse_at error.span (Lower.describe_error error)
  | Ok lowered -> (
      let accepted =
        locality_checked (Mono.layout mono) (validated (Core_check.check lowered))
      in
      let checked = Locality_check.program accepted in
      match Call_limits.check (Mono.layout mono) checked with
      | Error error -> refuse_at error.span (Call_limits.describe_error error)
      | Ok () -> (
          effects_held (Mono.layout mono) checked;
          let (_ : Layout.shapes) = shapes_of (Mono.layout mono) descriptors checked in
          accepted))

(* [mono] is the program as written.  Where the work runs out in the matches and
   the functions' own instances took more of it than any match, it is the
   largest function that is refused and not the match. *)
let with_trees work mono bit_tests names checked =
  match
    Match_compile.program ~work names Heuristic bit_tests ~limit:Match_compile.max_work
      checked
  with
  | Ok decided -> validated (Core_check.check decided)
  | Error (Program_too_large { span; steps; _ } as error) ->
      let largest = Mono.too_large work mono in
      let refused =
        if largest.steps > steps then
          refused_at largest.declared_at (Mono.describe_error (Too_large largest))
        else refused_at span (Match_compile.describe_error error)
      in
      raise (Out_of_work [ refused ])
  | Error (Match_too_large { span; _ } as error) ->
      refuse_at span (Match_compile.describe_error error)

let validated_ssa stage (verdict : (Ssa_check.t, Ssa_check.failure) result) =
  match verdict with
  | Ok checked -> checked
  | Error failure ->
      internal
        (at failure.span
           ("Ssa_check: " ^ stage
           ^ Ssa_check.invariant_name failure.invariant
           ^ ": " ^ failure.what))

(* The SSA form of [decided], whose values [names] numbered, its closures
   held to [captures], those of the core program the locality verdict
   read, and the layout of its objects. *)
let ssa options layout names captures decided =
  let built =
    validated_ssa "" (Ssa_check.check captures (Ssa_build.program Jump_to_entry names decided))
  in
  let folded =
    validated_ssa "after switch folding: " (Switch_folding.program options.switches built)
  in
  let held =
    validated_ssa "after local refs: " (Local_refs.program options.refs names folded)
  in
  let measured =
    validated_ssa "after known lengths: " (Known_lengths.program options.lengths held)
  in
  let ranged =
    validated_ssa "after known ranges: " (Known_ranges.program options.ranges options.addresses names measured)
  in
  let numbered =
    validated_ssa "after value numbering: "
      (Value_numbering.program options.repeats options.objects ranged)
  in
  let held =
    validated_ssa "after constant objects: "
      (Constant_objects.program options.constructions layout numbered)
  in
  let flat, layout =
    match Flat_refs.program options.flat_refs layout held with
    | Ok flat -> flat
    | Error failure -> (validated_ssa "after flat refs: " (Error failure), layout)
  in
  let flat =
    validated_ssa "after forwarding: "
      (Forwarding.program options.forwarding options.objects names flat)
  in
  ( validated_ssa "after sinking: " (Sinking.program options.sinking layout names flat),
    layout )

let validated_slots layout checked slots =
  match Slots_check.check layout checked slots with
  | Ok assigned -> assigned
  | Error failure ->
      internal ("Slots_check: " ^ Slots_check.invariant_name failure.invariant)

(* The slots of [built], its tests made at their branches first where
   [options.branches] says so, its loops then turned where
   [options.loop_tests] does, and the constants a loop's passes load
   loaded before it where [options.loop_constants] does. *)
let assigned options names layout built =
  let fused =
    validated_ssa "after branch fusion: " (Branch_fusion.program options.branches layout built)
  in
  let checked =
    validated_ssa "after held bounds: "
      (Held_bounds.program options.loop_tests layout names fused)
  in
  let checked =
    validated_ssa "after loop constants: "
      (Loop_constants.program options.loop_constants
         (Slots.func options.coalescing options.branches options.additions options.elements)
         options.additions layout names checked)
  in
  match Slots.program options.coalescing options.branches options.additions options.elements layout checked with
  | Ok slots -> validated_slots layout checked slots
  | Error refusal -> refuse (Slots.describe refusal)

(* The validated core program, after the verdict on the limits of a call,
   with the calls through a value of known code made direct as
   [options.value_calls] says (Known_closures): under [All] every one, the
   calls the locality rules read through a value's type among them, under
   [Known_names] only the calls lowering made direct; each read from the
   closure identities [checked] carries, which lowering's fixpoint marked,
   so nothing is solved again.  Then each full application of a function
   that only builds a closure made a call of the closure's code
   (Arity_raising), whose own validation of its output is the one taken. *)
let raised options names layout checked =
  validated
    (Arity_raising.program options.arity names layout
       (Known_closures.direct_calls options.value_calls checked))

let emitted options layout shapes constants assigned =
  match
    Emit.program options.search options.order options.jumps options.merging options.fields
      options.field_sums options.move_pairs options.counts layout shapes constants assigned
  with
  | Ok program -> program
  | Error refusal -> refuse (Emit.describe refusal)

let sections (functions : Emit.func list) =
  let codes = List.map (fun (func : Emit.func) -> func.code) functions in
  match Code_sections.write codes with
  | Ok sections -> sections
  | Error rule -> refuse (Code_sections.describe codes rule)

(* Every field of Layout's shapes fits once the count does, so an argument
   error of the writer is the compiler's. *)
let shape_section (emitted : Emit.program) shapes =
  match
    Shape_section.write
      (Shape_entries.entries ~function_id:emitted.function_id shapes)
  with
  | exception Invalid_argument what -> Internal_error.unlocated what
  | Ok section -> section
  | Error rule ->
      refuse
        ((Image.shape_rule_info rule).name
        ^ ": the program's shapes do not fit an image")

(* The constant section, placed from the SSA program's objects, the ones
   liveness and emission look constructors up in, and the singletons that
   only a message names. *)
let placed_constants shapes descriptors assigned =
  match
    Constant_section.place shapes
      (Schema_entries.with_singletons descriptors
         (Slots_check.program assigned).objects)
  with
  | Ok placed -> placed
  | Error refusal -> refuse (Constant_section.describe refusal)

type built_sound = { sound : Recorded_sounds.t; in_image : bool }

type t = {
  assigned : Slots_check.t;
  emitted : Emit.program;
  sections : Code_sections.t;
  shapes : Shape_section.t;
  schemas : Schema_section.t;
  constants : string;
  messages : string;  (* what the listing says of the descriptors *)
  message_limit : int;
  shared_heap : Container.shared_heap option;
  text_ring_bytes : int option;  (* of the queue of a program that says something *)
  classes : Container.process_class list;
  settings : Container.need list;
  depths : Call_depth.depth list;  (* of the calls of each class *)
  warnings : string list;
  manifest : Manifest.t;
  libraries : Libraries.t;
  sounds : built_sound list;
  services : string list;  (* the classes that have one, by its number *)
  gives_code : bool;  (* it is of the program with functions as code *)
  tests_at_calls : bool;  (* it has functions split at their first test *)
  instances : Mono.t option;  (* that program's, where it was made *)
  choices : Listing.choices;
}

(* [run ()], or the diagnostics of a stage that refused it.  An internal error
   is no answer: it stops the build. *)
let unless_refused run =
  match run () with
  | made -> Ok made
  | exception Stopped (Refused refused) -> Error refused

(* A core program that match compilation and the stages after it take: [core],
   made with names from [names] over the datatypes [layout] lays out, its
   closures held to [captures], those that the locality verdict on it read.
   [messages] are its own: a descriptor names the program's instances of the
   datatypes, which two programs do not share. *)
type source = {
  names : Core_name.supply;
  layout : Layout.t;
  captures : Ssa_check.captures;
  messages : App_messages.t;
  core : Core_check.t;
}

(* The source of the program [mono], which lowering made [accepted] of, with
   every call kept. *)
let source options names mono messages accepted =
  let layout = Mono.layout mono in
  {
    names;
    layout;
    captures = Ssa_check.captures accepted;
    messages;
    core =
      Inlining.reached (raised options names layout (Locality_check.program accepted));
  }

(* The program with functions as code within [figures], made from the program
   as written [mono]: its instances, and its names with the authority to lower it. *)
let with_functions_as_code work figures expansion mono =
  let names, authority = Core_name.program_names () in
  let coded =
    settled
      (Mono.with_code ~work names figures
         ~expanded:(Combinator_expansion.expands expansion)
         mono)
  in
  (names, authority, coded)

(* What the first build compiles, and what Inlining did to make it.  [build] is
   its options without the choices that change nothing in this program, so that
   the build with those choices given up is not made a second time. *)
type first = { build : options; from : source; report : Inlining.report }

(* The first build, of the program with functions as code [coded] where a call
   of it gives any, and of [written] otherwise, with the copies of
   [options.calls]. *)
let first_build options expansion ~services ~sendable ~written coded =
  let kept, closures =
    match coded with
    | Some (Error diagnostics) -> refuse_each diagnostics
    | Some (Ok (names, authority, mono)) when Mono.gives_code mono ->
        let messages = sendable mono in
        ( source options names mono messages (lowered authority expansion ~services messages mono),
          options.closures )
    | Some (Ok _) | None -> (Lazy.force written, Keep_closures)
  in
  let core, report = Inlining.program options.calls kept.names kept.layout kept.core in
  let calls = if report.copies > 0 || report.in_guards > 0 then options.calls else Keep_calls in
  let core, first_tests =
    match Inlining.with_first_tests options.first_tests kept.names kept.layout core with
    | Some core -> (core, options.first_tests)
    | None -> (core, Test_in_callee)
  in
  { build = { options with closures; calls; first_tests }; from = { kept with core }; report }

(* Whether [build] compiles the program as written with every call kept. *)
let as_written build =
  build.closures = Mono.Keep_closures
  && build.calls = Inlining.Keep_calls
  && build.first_tests = Inlining.Test_in_callee

(* The plainest build of the program that [build] is of: every choice that
   holds a value in slots for longer is off, and so is each that can take
   more slots or code in some programs.  Every option is named, so that a new one
   states here whether it is such a choice; one kept as [build] has it is not.
   [closures], [calls], [first_tests], [arity] and [value_calls] say which
   program is built, which is settled before a build starts. *)
let plainest build =
  {
    search = build.search;
    order = build.order;
    jumps = Jump_as_written;
    merging = build.merging;
    fields = build.fields;
    arity = build.arity;
    value_calls = build.value_calls;
    refs = Keep_refs;
    switches = build.switches;
    lengths = Read_each_time;
    ranges = build.ranges;
    addresses = build.addresses;
    objects = By_type_alone;
    repeats = Compute_again;
    constructions = build.constructions;
    sinking = Keep_places;
    flat_refs = Keep_objects;
    forwarding = Read_after_joins;
    loop_tests = Keep_tests;
    loop_constants = Load_at_uses;
    coalescing = build.coalescing;
    bit_tests = Each_rule;
    closures = build.closures;
    branches = Compare_then_branch;
    additions = Load_constant;
    elements = build.elements;
    field_sums = build.field_sums;
    move_pairs = build.move_pairs;
    counts = build.counts;
    calls = build.calls;
    first_tests = build.first_tests;
  }

(* What a refused program is built without, each step one choice, or those that
   go together, at its setting in [plainest].  A new choice goes to the
   front of this list: see [in_order].  These are given up before the program
   with functions as code and copies is. *)
let given_up_first =
  [
    (* What a ref was loaded or stored with is held to its last read, over
       joins and loops. *)
    (fun build -> { build with forwarding = (plainest build).forwarding });
    (* What an array or a ref holds is held over the writes of others of its
       type. *)
    (fun build -> { build with objects = (plainest build).objects });
    (* A length read before a loop is held over it, for each array the loop asks. *)
    (fun build -> { build with lengths = (plainest build).lengths });
    (* What a ref holds takes a slot for each word while it is read later, or
       while its holder is built, where the object takes one. *)
    (fun build ->
      { build with refs = (plainest build).refs; flat_refs = (plainest build).flat_refs });
    (* Work done later holds what it reads for longer, two operands where one
       result was, and a jump passed goes further than the jump.  The loads of
       matches still move. *)
    (fun build ->
      { build with
        sinking =
          (match build.sinking with
          | Sinking.Sink | Sink_loads -> Sinking.Sink_loads
          | Keep_places -> Keep_places);
        jumps = (plainest build).jumps });
    (* A constant or a bound that a loop holds takes a slot over the loop, and a
       value used again one from its first use to its last. *)
    (fun build ->
      { build with
        loop_constants = (plainest build).loop_constants;
        loop_tests = (plainest build).loop_tests;
        repeats = (plainest build).repeats });
  ]

(* What is given up only of the program as written with every call kept: the
   first of these gains as many steps as copies do, and shortens the code.  A
   new choice put here could refuse programs that compiled before it. *)
let given_up_last =
  [
    (* A test made at its branch keeps two operands where one result was, and
       the place of an added constant can leave a later value less room. *)
    (fun build ->
      { build with
        branches = (plainest build).branches;
        additions = (plainest build).additions });
    (* Bit tests that trees share can take more code and slots than each
       rule's own. *)
    (fun build -> { build with bit_tests = (plainest build).bit_tests });
    (* A moved load is a copy on each path that needs it. *)
    (fun build -> { build with sinking = (plainest build).sinking });
  ]

let choices_given_up = given_up_first @ given_up_last

(* [build], then without each of [choices] alone, then the same of the build
   without the first of them.  What follows [build] and the builds without one is
   every build that a compiler without the first choice would try, so a choice
   put to the front refuses no program that compiled before it.  A choice that
   takes slots in one program saves them in another, so no single line of builds
   that only gives up more would do. *)
let rec in_order choices build =
  match choices with
  | [] -> [ build ]
  | first :: others ->
      (build :: List.map (fun give_up -> give_up build) others) @ in_order others (first build)

(* [items] without each that an earlier one equals. *)
let distinct items =
  List.rev
    (List.fold_left
       (fun earlier item -> if List.mem item earlier then earlier else item :: earlier)
       [] items)

(* The builds of the program as written with every call kept, tried in order
   after those with its functions as code and copies, which fill a caller's
   frame.  Only the stages after a choice count what a frame holds, a branch
   spans and an app's stack has room for. *)
let builds_as_written options =
  distinct
    (in_order choices_given_up
       { options with closures = Keep_closures; calls = Keep_calls; first_tests = Test_in_callee })

let built_plainest =
  "the program is so large that it was built in the plainest way alone: its image can be much \
   larger, and run slower, than that of a smaller program; split it, or use its largest \
   functions with fewer types"

(* What the builds tried so far leave to the next: the [work] they count in, each
   build [refused] with its diagnostics, the last first, whether one was [made]
   since the work was fresh, and, once the work has run out, what took it where
   no stage had refused a build before. *)
type tried = {
  work : Work.t;
  refused : (options * refused list) list;
  made : bool;
  ran_out : refused list option option;
}

(* How a build is made: [Again] after a refused one, which counts in the work;
   [Plainest_left], the last there is once the work has run out. *)
type turn = First | Again | Plainest_left

(* [first_accepted ~afresh run tried builds]: [run turn tried build from] of the
   first of [builds] that no stage refuses.  Where the work runs out, what is
   left is the first build of the program as written with its calls kept, if it
   was not tried yet, and the last build, the plainest and likeliest to fit; the
   work [afresh] gives is for them.  Where no build is made, the refusal is that
   of the first of the program as written: the one the program has with functions
   as code and copies off; where none of those was refused, that of the first
   build; and where no stage refused any before the work ran out, what took
   it. *)
let rec first_accepted ~afresh run tried = function
  | [] -> (
      let in_order = List.rev tried.refused in
      match (tried.ran_out, List.find_opt (fun (build, _) -> as_written build) in_order, in_order) with
      | Some (Some took), _, _ -> refuse_each took
      | _, Some (_, diagnostics), _ | _, None, (_, diagnostics) :: _ -> refuse_each diagnostics
      | _, None, [] -> Internal_error.unlocated "Driver: a program with no build")
  | (build, from) :: rest -> (
      let turn =
        if Option.is_some tried.ran_out && List.is_empty rest then Plainest_left
        else if tried.made then Again
        else First
      in
      match unless_refused (fun () -> run turn tried build from) with
      | Ok built -> built
      | Error diagnostics ->
          let refused = (build, diagnostics) :: tried.refused in
          first_accepted ~afresh run { tried with refused; made = true } rest
      | exception Out_of_work took ->
          let ran_out =
            match tried.ran_out with
            | Some _ as before -> before
            | None -> Some (if List.is_empty tried.refused then Some took else None)
          in
          let left =
            match List.rev rest with
            | [] -> []
            | plainest :: earlier when not (as_written build) ->
                let written = List.find_opt (fun (build, _) -> as_written build) (List.rev earlier) in
                Option.to_list written @ [ plainest ]
            | plainest :: _ -> [ plainest ]
          in
          first_accepted ~afresh run { tried with work = afresh (); made = false; ran_out } left)

(* What the listing says of the choices that the program as written has no
   part in: what was made for the first build, and, where [built] is of the
   program as written, why the builds with it were [refused]. *)
let choices_of options instances first ~built ~in_guards ~refused : Listing.choices =
  {
    report =
      (match (options.calls, first) with
      | Copy_calls _, Ok { report; _ } -> Some report
      | Keep_calls, _ | _, Error _ -> None);
    in_guards;
    instances = Option.map Mono.describe instances;
    refused =
      (if as_written built then
         distinct
           (List.concat_map
              (fun (build, diagnostics) ->
                if as_written build then [] else texts diagnostics)
              refused)
       else []);
  }

(* A process class as it goes into the image, how deep its calls go, and what the
   build says of its stated stack. *)
type sized = {
  built : Container.process_class;
  depth : Call_depth.depth;
  cautions : string list;
}

(* The shared heap and the process classes of an emitted program, from the ring of its
   text queue, the depth of its calls and the function ID of each entry. *)
type classes_of_program =
  Emit.program ->
  text_ring_bytes:int option ->
  Call_depth.t ->
  int list ->
  Container.shared_heap option * sized list

(* The ring of the text queue of a program with an instruction that says a text, and
   none of any other. *)
let text_ring (emitted : Emit.program) =
  let says code (pc, _) =
    match Instruction.decode code ~pc with
    | Ok { opcode; _ } -> opcode = Isa_types.Opcode_log
    | Error _ -> Internal_error.unlocated "an emitted instruction that does not decode"
  in
  let speaks ({ code; origins; _ } : Emit.func) = List.exists (says code.code) origins in
  if List.exists speaks emitted.functions then Some Budget.text_queue_bytes else None

(* A program as every build of it starts: checked, instantiated and lowered,
   which no option changes.  A build takes further names from [names], which
   only grows, so the builds of one program do not meet. *)
type prepared = {
  work : Work.t;  (* what preparing it took, which its builds go on from *)
  names : Core_name.supply;
  mono : Mono.t;
  sendable : Mono.t -> App_messages.t;
  messages : App_messages.t;
  services : string list;
  message_limit : int;
  classes : App_messages.t -> classes_of_program;
  settings : Container.need list;
  manifest : Manifest.t;
  libraries : Libraries.t;
  sounds : Recorded_sounds.t list;
  expansion : Combinator_expansion.t;
  accepted : Locality_check.accepted;
}

(* The program [text], as [typed] types it, prepared to be built from
   [entries], those of the process classes [class_names], of which the ones at the
   positions [spawned] start no process with the app, its messages under
   [message_limit], its services those of the classes [services] in the order
   of their numbers.  [manifest] is what they were read from.  [classes] gives,
   of the messages of the program, the process classes of an emitted program
   from the function ID of each entry and the depth of its calls, or refuses
   either as a stage does.  The program as written is lowered and put to every
   check here, whatever the options, so no choice changes a verdict on the
   source. *)
let prepare_from ~typed ~class_names ~services ~entries ~spawned ~message_limit ~on_limit ~classes ~settings
    ~libraries ~sounds ~manifest ~path text =
  let work = Work.fresh () in
  let names, authority = Core_name.program_names () in
  let elaborated = checked (typed (parsed ~path text)) in
  let mono = settled (Mono.program ~work ~spawned names (written elaborated) entries) in
  let classes = classes mono in
  let sendable = sendable ~message_limit ~on_limit ~class_names in
  let messages = sendable mono in
  (* What the manifest states of the mailboxes is judged here, on the program as
     written; each build then takes its classes from its own messages. *)
  let (_ : classes_of_program) = classes messages in
  let expansion = Combinator_expansion.of_checked elaborated in
  let accepted = lowered authority expansion ~services messages mono in
  { work; names; mono; sendable; messages; services; message_limit; classes; settings; manifest; libraries; sounds;
    expansion; accepted }

(* Whether [objects], the constants of an image, hold the bytes of [sound].  A sound
   that no code of the image reads leaves no constant, and two of the same bytes are
   one. *)
let holds (objects : Core_ir.constant_object list) ({ bytes; _ } : Recorded_sounds.t) =
  List.exists
    (fun (constant : Core_ir.constant_object) ->
      match constant.contents with
      | Byte_string held -> String.equal held bytes
      | Elements _ | Construction _ | Singleton _ | Closure _ -> false)
    objects

(* The build of a prepared program with [options]. *)
let built options
    { work; names; mono; sendable; messages; services; message_limit; classes; settings; manifest; libraries; sounds;
      expansion; accepted } =
  let afresh () = Work.copy work in
  let written = lazy (source options names mono messages accepted) in
  let with_code = afresh () in
  let coded =
    match options.closures with
    | Keep_closures -> None
    | Give_code figures ->
        Some (unless_refused (fun () -> with_functions_as_code with_code figures expansion mono))
  in
  (* Where no function is given as code the program is built as written, and what
     settling it again took does not count. *)
  let work =
    match coded with
    | Some (Ok (_, _, coded)) when Mono.gives_code coded -> with_code
    | Some (Ok _ | Error _) | None -> afresh ()
  in
  let instances =
    match coded with
    | Some (Ok (_, _, mono)) -> Some mono
    | Some (Error _) | None -> None
  in
  let first = unless_refused (fun () -> first_build options expansion ~services ~sendable ~written coded) in
  (* A build after a refused one mostly has the program and the bit tests of the
     one before, so the trees of its matches, and the size of the program with
     them, are kept and not made again. *)
  let decided = ref [] in
  let decide work build ({ names; core; _ } : source) =
    let same (bit_tests, program, _) = bit_tests = build.bit_tests && program == core in
    match List.find_opt same !decided with
    | Some (_, _, made) -> made
    | None ->
        let program = with_trees work mono build.bit_tests names core in
        let size =
          List.fold_left
            (fun size (func : Core_ir.func) -> size + Core_tree.size func.body)
            0 (Core_check.program program).functions
        in
        decided := (build.bit_tests, core, (program, size)) :: !decided;
        (program, size)
  in
  let run turn { work; refused; _ } build from =
    let ({ names; layout; captures; messages; core } as source) = Lazy.force from in
    let descriptors = App_messages.descriptors messages in
    let program, size = decide work build source in
    (match turn with
    | First | Plainest_left -> ()
    | Again -> ( try Work.again work size with Work.Exhausted -> raise (Out_of_work [])));
    let decided, in_guards = Inlining.program build.calls names layout program in
    (* A closure's shape goes with its code, which the passes drop where
       nothing reaches it. *)
    let built, layout = ssa build layout names captures decided in
    let shapes = shapes_of layout descriptors decided in
    let assigned = assigned build names layout built in
    let constants = placed_constants shapes descriptors assigned in
    let emitted = emitted build layout shapes constants assigned in
    let entries = List.map emitted.function_id (Core_check.program core).entries in
    let depths = Call_depth.of_program emitted (Slots_check.program assigned).functions shapes in
    let text_ring_bytes = text_ring emitted in
    let shared_heap, classes = classes messages emitted ~text_ring_bytes depths entries in
    {
      assigned;
      emitted;
      sections = sections emitted.functions;
      shapes = shape_section emitted shapes;
      schemas =
        Schema_section.write (Schema_entries.entries shapes constants descriptors);
      messages = Message_listing.text ~message_limit shapes descriptors;
      constants = Emit.constant_bytes layout constants;
      message_limit;
      shared_heap;
      text_ring_bytes;
      classes = List.map (fun { built; _ } -> built) classes;
      depths = List.map (fun { depth; _ } -> depth) classes;
      settings;
      warnings =
        (match turn with
        | First | Again -> []
        | Plainest_left -> [ built_plainest ])
        @ List.concat_map (fun { cautions; _ } -> cautions) classes;
      manifest;
      libraries;
      sounds =
        List.map
          (fun sound -> { sound; in_image = holds (Slots_check.program assigned).objects sound })
          sounds;
      services;
      gives_code = build.closures <> Keep_closures;
      tests_at_calls = build.first_tests <> Test_in_callee;
      instances;
      choices = choices_of options instances first ~built:build ~in_guards ~refused;
    }
  in
  let tried = { work; refused = []; made = false; ran_out = None } in
  let of_program from builds = List.map (fun build -> (build, from)) builds in
  let as_written_from from = of_program from (builds_as_written options) in
  match first with
  | Ok { build; from; _ } when as_written build ->
      first_accepted ~afresh run tried (as_written_from (lazy from))
  | Ok { build; from; _ } ->
      first_accepted ~afresh run tried
        (of_program (lazy from) (distinct (in_order given_up_first build)) @ as_written_from written)
  | Error refused -> first_accepted ~afresh run { tried with refused = [ (options, refused) ] } (as_written_from written)

(* The module's one exit: a refusal or the internal-error funnel's stop as
   its [refusal]. *)
let caught run =
  match run () with
  | result -> Ok result
  | exception Stopped refusal -> Error refusal
  | exception Out_of_work refused -> Error (Refused refused)
  | exception Internal_error.Stop { span = Some span; what } ->
      Error (Internal (at span what))
  | exception Internal_error.Stop { span = None; what } ->
      Error (Internal what)

(* What a refusal of a message's type adds where the file leaves out the limit
   and another could admit the type. *)
let limit_unstated (app : Toml_table.t) (refusal : Sendable.refusal) =
  let key = "max_message_bytes" in
  let so limit advice =
    Printf.sprintf "; %s, so the limit is %d: %s" (Toml_table.without app key) limit advice
  in
  let stating figure = Toml_table.adding app (Printf.sprintf "%s = %s" key figure) in
  match refusal with
  | _ when Toml_table.states app key -> ""
  | Beyond_limit { smallest; limit } when smallest <= Image.greatest_message_limit ->
      so limit (stating (string_of_int smallest))
  | Too_many_words { limit; _ } ->
      so limit (stating (Printf.sprintf "FIGURE, below %d, where a smaller one admits it" limit))
  | Beyond_limit _ | Holds _ | Too_many_slots _ | Too_many_objects _ -> ""

(* The ring of a class: the mailbox and the argument of a spawned process, which
   arrive in it, its bytes, and how many watches of its devices the program sets. *)
type ring = {
  mailbox : Container.mailbox option;
  argument : int option;
  mailbox_bytes : int64;
  watches : int;
}

(* The bytes of the largest record of a message of [figures] that [message_limit]
   lets through. *)
let record_bytes ~message_limit (figures : Sendable.figures) =
  let largest = min figures.largest message_limit in
  Int64.of_int
    (Image.record_framing_bytes
    + (Image.word_bytes * ((largest + Image.word_bytes - 1) / Image.word_bytes)))

(* The ring of the class at the position [entry]: the descriptors of its messages
   and, for a spawned class, of its argument, and the bytes and registrations that
   its table states or the defaults.  A ring holds the largest message and the
   largest argument that get past [message_limit], one of them at a time, beside a
   marker for each registration: a default that does not is raised, a stated one
   refused.  A mailbox that no operation of the program uses takes no memory, since
   no process sends to it, and a spawned class with none has the least ring for its
   argument.  A class has registrations by default where the program registers a
   message of its type, and one more for each of its [devices] whose watch the
   program sets with one, since a device has one watch however often it is set. *)
let ring_of messages ~message_limit entry (stated : Manifest.process_class)
    (devices : Process_entry.device list) =
  let refuse_key key format = Toml_table.refuse_key stated.table key format in
  let argument = App_messages.argument messages ~entry in
  let for_argument =
    Option.fold ~none:0L
      ~some:(fun ({ figures; _ } : App_messages.numbered) -> record_bytes ~message_limit figures)
      argument
  in
  let argument =
    Option.map (fun ({ number; figures = _ } : App_messages.numbered) -> number) argument
  in
  match (App_messages.mailbox messages ~entry, stated.mailbox_bytes, stated.registrations) with
  | No_mailbox, Some _, _ when Option.is_none argument ->
      refuse_key "mailbox_bytes" ": the entry of the class takes no mailbox"
  | No_mailbox, _, Some registrations when registrations > 0 ->
      refuse_key "registrations"
        ": the entry of the class takes no mailbox, which a registration delivers to"
  | (No_mailbox | Never_used), stated_bytes, _ ->
      let mailbox_bytes =
        match stated_bytes with
        | Some bytes when Option.is_some argument ->
            if bytes >= for_argument then bytes
            else
              refuse_key "mailbox_bytes"
                " is %Ld, and the class needs %Ld, for the argument of a spawned process" bytes
                for_argument
        | Some _ | None -> for_argument
      in
      { mailbox = None; argument; mailbox_bytes; watches = 0 }
  | Used { message = { number; figures }; registers; watched }, stated_bytes, stated_registrations
    ->
      let watches =
        List.length
          (List.filter (fun ({ kind; _ } : Process_entry.device) -> List.mem kind watched) devices)
      in
      let registrations =
        Option.value stated_registrations
          ~default:((if registers then Budget.default_registrations else 0) + watches)
      in
      let for_message = record_bytes ~message_limit figures in
      let markers = Int64.of_int (Image.marker_bytes * registrations) in
      let least = Int64.add (Int64.max for_message for_argument) markers in
      let largest =
        if for_argument > for_message then "the largest argument of a spawned process"
        else "its largest message"
      in
      let of_bytes mailbox_bytes =
        { mailbox = Some { descriptor = number; registrations }; argument; mailbox_bytes; watches }
      in
      (match stated_bytes with
      | None -> of_bytes (Int64.max least (Int64.of_int Budget.default_mailbox_bytes))
      | Some bytes when bytes >= least -> of_bytes bytes
      | Some bytes when registrations = 0 ->
          refuse_key "mailbox_bytes" " is %Ld, and the mailbox needs %Ld, for %s" bytes least largest
      | Some bytes ->
          refuse_key "mailbox_bytes"
            " is %Ld, and the mailbox needs %Ld, for %s and the markers of %d registrations%s" bytes
            least largest registrations
            (if Option.is_some stated_registrations then ""
             else
               Printf.sprintf
                 ", as many as a class has that states none: write mailbox_bytes = %Ld, or add \
                  registrations = COUNT, the most timers, monitors, reply targets and watches of \
                  devices that a process of it holds at once"
                 least))

let bytes_of (depth : Call_depth.depth) = Int64.of_int (Image.word_bytes * depth.words)

(* The stack of a class: what its table states; or what the calls occupy, where
   that has a bound; or the default, or the part that is known where it is more. *)
let stack_of (stated : Manifest.process_class) (depth : Call_depth.depth) =
  match (stated.stack_bytes, depth.unbounded) with
  | Some bytes, _ -> bytes
  | None, None -> bytes_of depth
  | None, Some _ -> Int64.max (Int64.of_int Budget.default_stack_bytes) (bytes_of depth)

(* What a slot of a class takes beside its heap. *)
let beside_heap (stated : Manifest.process_class) { mailbox_bytes; _ } depth =
  Int64.add (stack_of stated depth) (Int64.add stated.scratch_bytes mailbox_bytes)

(* What to say of a stated stack that the deepest calls do not fit.  It is no
   refusal: the program may never make those calls. *)
let short_stack (stated : Manifest.process_class) (depth : Call_depth.depth) =
  let key = "stack_bytes" and needed = bytes_of depth in
  match (stated.stack_bytes, depth.unbounded) with
  | Some bytes, None when bytes < needed -> (
      match
        Toml_table.judged (fun () ->
            Toml_table.refuse_key stated.table key
              " is %Ld, and the calls %s need %Ld: a process that gets that deep stops with \
               StackLimit; write %s = %Ld, or remove the line and the build writes it"
              bytes (Project_listing.chain depth) needed key needed)
      with
      | Ok no_warning -> no_warning
      | Error { text; place = _ } -> Some text)
  | Some _, _ | None, _ -> None

(* What to say of stated registrations that are fewer than the [watches] that a
   process of the class can set.  It is no refusal: the build knows the kinds that
   the program watches and not the devices, so the class may set fewer. *)
let few_registrations (stated : Manifest.process_class) ~watches =
  let key = "registrations" in
  match stated.registrations with
  | Some registrations when registrations < watches -> (
      match
        Toml_table.judged (fun () ->
            Toml_table.refuse_key stated.table key
              " is %d, and the class is handed %d of a kind of device that the program watches, \
               each watch taking one: a process that watches them all stops with Quota; write %s = \
               %d, and one more for each timer, monitor and reply target, or remove the line and the build \
               writes it"
              registrations watches key watches)
      with
      | Ok no_warning -> no_warning
      | Error { text; place = _ } -> Some text)
  | Some _ | None -> None

(* The app of the source [text], of [libraries], [sounds] and [manifest], prepared to
   be built. *)
let prepare ~kinds ~libraries ~sounds ~(manifest : Manifest.t) ~path text =
  let need_of requests ({ field; kind } : Process_entry.device) : Container.need =
    { kind = (Device_kind.named kinds kind).identification; name = field;
      request = Some (List.assoc field requests) }
  in
  let class_of (emitted : Emit.program) (stated : Manifest.process_class) ring needs entry depth =
    let frame = Image.word_bytes * ((List.nth emitted.functions entry).code.last_slot + 1) in
    (match stated.stack_bytes with
    | Some bytes when Int64.compare bytes (Int64.of_int frame) < 0 ->
        refuse
          (Printf.sprintf
             "process class %s: stack_bytes is %Ld, and the frame of its entry function alone needs %d"
             stated.name bytes frame)
    | Some _ | None -> ());
    let built : Container.process_class =
      {
        entry;
        start = stated.start;
        slots = stated.slots;
        memory = stated.memory;
        mailbox = ring.mailbox;
        argument = ring.argument;
        mailbox_bytes = ring.mailbox_bytes;
        restart = stated.restart;
        stack_bytes = stack_of stated depth;
        heap_space_bytes = stated.heap_space_bytes;
        scratch_bytes = stated.scratch_bytes;
        needs;
      }
    in
    { built;
      depth;
      cautions = List.filter_map Fun.id [ short_stack stated depth; few_registrations stated ~watches:ring.watches ]
    }
  in
  let entries = List.map (fun (stated : Manifest.process_class) -> stated.entry) manifest.classes in
  let spawned =
    List.concat
      (List.mapi
         (fun position (stated : Manifest.process_class) ->
           if stated.start = 0 then [ position ] else [])
         manifest.classes)
  in
  let message_limit = manifest.max_message_bytes in
  let classes mono messages =
    let taken = Mono.needs mono in
    let rings =
      placed (fun () ->
          List.mapi
            (fun entry (stated, devices) -> ring_of messages ~message_limit entry stated devices)
            (List.combine manifest.classes taken))
    in
    let requests =
      match Project_needs.requests manifest ~kinds taken with
      | Ok requests -> requests
      | Error refused -> refuse_each [ refused ]
    in
    let given = List.combine rings (List.map (List.map (need_of requests)) taken) in
    fun emitted ~text_ring_bytes depths ids ->
      let classes =
        List.map2
          (fun (stated, (ring, needs)) id -> (stated, ring, needs, id, Call_depth.from depths id))
          (List.combine manifest.classes given) ids
      in
      let shared_heap =
        Shared_heap.range ~text_ring_bytes
          (List.map
             (fun (stated, ring, _, _, depth) -> (stated, beside_heap stated ring depth))
             classes)
      in
      ( shared_heap,
        List.map
          (fun (stated, ring, needs, id, depth) -> class_of emitted stated ring needs id depth)
          classes )
  in
  let services =
    List.map (fun (service : Infer.service) -> service.class_name)
      (List.filter_map service_of manifest.classes)
  in
  prepare_from ~typed:(typed_app ~kinds ~libraries ~sounds manifest)
    ~class_names:(List.map (fun (stated : Manifest.process_class) -> stated.name) manifest.classes)
    ~services ~entries ~spawned ~message_limit ~on_limit:(limit_unstated manifest.app) ~classes
    ~settings:(Project_needs.settings manifest ~kinds)
    ~libraries ~sounds ~manifest ~path text

let app ?(sounds = []) options ~kinds ~libraries ~manifest ~path text =
  caught (fun () -> built options (prepare ~kinds ~libraries ~sounds ~manifest ~path text))

let prepared ~path text =
  caught (fun () -> prepare ~kinds:(Basis.kinds ()) ~libraries:(Libraries.none []) ~sounds:[] ~manifest:Manifest.none
        ~path text)

let build options prepared = caught (fun () -> built options prepared)
let program options ~path text = Result.bind (prepared ~path text) (build options)

let process_classes ({ classes; _ } : t) = classes
let depths t = t.depths
let warnings t = t.warnings
let sounds ({ sounds; _ } : t) = sounds
let gives_code t = t.gives_code

let device_kinds ~kinds ({ classes; settings; _ } : t) =
  let needs =
    List.concat_map (fun ({ needs; _ } : Container.process_class) -> needs) classes @ settings
  in
  let needed ({ identification; _ } : Device_kind.t) =
    List.exists (fun ({ kind; _ } : Container.need) -> String.equal kind identification) needs
  in
  Kinds_c.by_name kinds |> List.filter needed

let tests_at_calls t = t.tests_at_calls
let instances t = t.instances
let sections t = t.sections
let shapes t = t.shapes
let constants t = t.constants
let duplicate_bytes t = t.emitted.duplicate_bytes

(* What [facts] gives of each function by the PC of its instruction, by the
   PC in the code section. *)
let by_section_pc t facts =
  let functions = t.emitted.functions in
  let entries =
    Code_sections.entries (List.map (fun (func : Emit.func) -> func.code) functions)
  in
  List.concat
    (List.map2
       (fun entry func -> List.map (fun (pc, fact) -> (entry + pc, fact)) (facts func))
       entries functions)

let closure_sites t = by_section_pc t (fun func -> func.closure_sites)

let stop t ~pc ~continuations =
  let origins = by_section_pc t (fun func -> func.origins) in
  (* Each call that returns, by the PC after it. *)
  let calls =
    List.filter_map
      (fun (at, place) ->
        match Instruction.decode t.sections.code_section ~pc:at with
        | Ok instruction
          when List.mem instruction.opcode Isa_types.[ Opcode_call; Opcode_callc ] ->
            Some (at + Instruction.length instruction, place)
        | Ok _ | Error _ -> None)
      origins
  in
  let found places at =
    match List.assoc_opt at places with
    | Some place -> Place.chain place
    | None -> invalid_arg "Driver.stop: no instruction, or no call, there"
  in
  found origins pc @ List.concat_map (found calls) continuations

(* A file of the program is named without its directories, one of the Basis or of
   a library by the path that the compiler gives it, which is one wherever the
   library lies. *)
let rec debug_place place : Debug_section.place =
  let { Place.span; written_in; reached_by; _ } = place in
  let path = Source_text.escaped_path span.file in
  let source, file =
    match Source_text.owner span.file with
    | Basis | Library _ -> (Image_types.Library, path)
    | Program -> (Image_types.Program, Filename.basename path)
  in
  { file; source; func = Core_name.func_name written_in; line = span.start.line;
    column = span.start.column; entered_at = Option.map debug_place reached_by }

let debug_section t =
  match by_section_pc t (fun func -> func.origins) with
  | [] -> None
  | origins -> Some (Debug_section.write (List.map (fun (pc, place) -> (pc, debug_place place)) origins))

let image ?(debug = false) t = caught (fun () ->
    let debug = if debug then debug_section t else None in
    Container.write ?debug t.sections t.shapes ~schemas:t.schemas ~constants:t.constants
    ~message_limit:t.message_limit ~shared_heap:t.shared_heap ~text_ring_bytes:t.text_ring_bytes
      ~settings:t.settings ~classes:t.classes)

let places ~kinds t =
  let kind_of (need : Container.need) =
    let is_its ({ identification; _ } : Device_kind.t) = String.equal need.kind identification in
    List.find is_its (device_kinds ~kinds t)
  in
  Project_places.text t.manifest ~kind_of ~settings:t.settings ~shared_heap:t.shared_heap t.classes

let listing (t : t) =
  caught (fun () ->
      Project_listing.text t.manifest ~libraries:t.libraries ~text_ring_bytes:t.text_ring_bytes
        ~shared_heap:t.shared_heap (List.combine t.classes t.depths)
      ^ Listing.text t.choices t.assigned t.emitted t.sections ~messages:t.messages ~services:t.services)
