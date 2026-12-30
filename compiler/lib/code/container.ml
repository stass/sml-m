(* The writer of an image's container.

   The image is laid out in one pass: the header, the directory and then
   each section at the next aligned offset, so the sections ascend, are
   disjoint, start past the directory and are padded with the zero bytes
   the image starts as; the image ends at the end of its last section
   rounded up to the alignment.  The header and the records are written
   into that zeroed image field by field, each where spec/image places it,
   and the CRC last, over the image with its CRC field still zero. *)

(* The IEEE reflected CRC-32: polynomial 0xEDB88320, initial value and
   final mask all ones, one bit at a time. *)
let crc32_of_bytes bytes =
  let step crc =
    let shifted = Int32.shift_right_logical crc 1 in
    if Int32.equal (Int32.logand crc 1l) 1l then Int32.logxor shifted 0xEDB88320l else shifted
  in
  let add crc char =
    let crc = ref (Int32.logxor crc (Int32.of_int (Char.code char))) in
    for _ = 1 to 8 do
      crc := step !crc
    done;
    !crc
  in
  Int32.lognot (Bytes.fold_left add 0xFFFFFFFFl bytes)

let crc32 text = crc32_of_bytes (Bytes.of_string text)

let put image ~base field value =
  Image_word.put image ~writer:"Container.write" ~base field value

let put_wide image ~base field value =
  Image_word.put_wide image ~writer:"Container.write" ~base field value

let put_word image ~base field word =
  Image_word.put_word image ~writer:"Container.write" ~base field word

type mailbox = { descriptor : int; registrations : int }

type restart = {
  on_fault : Image.fault_policy;
  on_exit : Image.exit_policy;
  limit : int;
  window_ms : int64;
}

type value = Number of int64 | Text of string
type request = { device : string; values : value list; end_policy : int }
type need = { kind : string; name : string; request : request option }

type shared_heap = { share : int64; least : int64 }

type process_class = {
  entry : int;
  start : int;
  slots : int;
  memory : Image.process_memory;
  stack_bytes : int64;
  heap_space_bytes : int64 option;
  scratch_bytes : int64;
  mailbox : mailbox option;
  argument : int option;
  mailbox_bytes : int64;
  restart : restart option;
  needs : need list;
}

(* A request as its bytes: the header, the values, the name and the bytes of the
   values that are strings. *)
let request_text { device; values; end_policy } =
  if
    String.length device = 0
    || String.length device > Image.greatest_device_name
    || not
         (String.for_all
            (fun c -> Char.code c >= Image.least_name_byte && Char.code c <= Image.greatest_name_byte)
            device)
  then invalid_arg "Container: a request for a name that no board can print";
  let head = Bytes.make Image.device_request_size '\000' in
  put head ~base:0 Image.device_request_value_count (List.length values);
  put head ~base:0 Image.device_request_end_policy end_policy;
  put head ~base:0 Image.device_request_name_bytes (String.length device);
  let halves ~low ~high =
    let bytes = Bytes.make Image.request_value_size '\000' in
    put_word bytes ~base:0 Image.request_value_low low;
    put_word bytes ~base:0 Image.request_value_high high;
    Bytes.to_string bytes
  in
  let value = function
    | Number number ->
      halves ~low:(Int64.to_int32 number) ~high:(Int64.to_int32 (Int64.shift_right number 32))
    | Text text when String.length text <= Image.greatest_string_bytes ->
      halves
        ~low:(Int32.of_int (String.length text))
        ~high:(Int32.of_int Image.string_value)
    | Text _ -> invalid_arg "Container: a string of more bytes than a request holds"
  in
  let bytes = function Number _ -> "" | Text text -> text in
  String.concat ""
    ((Bytes.to_string head :: List.map value values) @ (device :: List.map bytes values))

(* The quota section: the message limit, the count of restarts and the range of
   the shared heap, zeros where no class shares, then the table of process
   classes, the table of restarts, the ring of the text queue where there is one, the
   count of the settings where there are any, and the table of the needs, those of the
   classes and then the settings, each table one entry after another, then the names of
   the needs, and last their requests. *)
let quota_section ~message_limit ~shared_heap ~text_ring_bytes ~settings classes =
  (* A heap of no byte is the image's mark of a class that shares. *)
  if
    List.exists (fun { heap_space_bytes; _ } -> heap_space_bytes = Some 0L) classes
    || Option.is_some shared_heap
       <> List.exists (fun { heap_space_bytes; _ } -> heap_space_bytes = None) classes
  then invalid_arg "Container: a heap of no byte, or a range of no class's heap";
  let restarts =
    List.concat
      (List.mapi
         (fun index { restart; _ } ->
           Option.to_list (Option.map (fun restart -> (index, restart)) restart))
         classes)
  in
  let restarts_at = Image.app_quota_size + (List.length classes * Image.process_class_size) in
  let needs = List.concat_map (fun { needs; _ } -> needs) classes @ settings in
  let text_at = restarts_at + (List.length restarts * Image.class_restart_size) in
  let settings_at = text_at + if text_ring_bytes = None then 0 else Image.app_text_size in
  let needs_at = settings_at + if settings = [] then 0 else Image.app_settings_size in
  let names_at = needs_at + (List.length needs * Image.process_need_size) in
  let names = String.concat "" (List.map (fun { name; _ } -> name) needs) in
  let request_of { request; _ } = Option.fold ~none:"" ~some:request_text request in
  let requests = List.map request_of needs in
  let requests_at = names_at + String.length names in
  let asked = String.concat "" requests in
  let section = Bytes.make (requests_at + String.length asked) '\000' in
  put section ~base:0 Image.app_quota_max_message_bytes message_limit;
  put section ~base:0 Image.app_quota_restart_count (List.length restarts);
  Option.iter
    (fun { share; least } ->
      put_wide section ~base:0 Image.app_quota_shared_heap_bytes share;
      put_wide section ~base:0 Image.app_quota_least_heap_bytes least)
    shared_heap;
  List.iteri
    (fun index { entry; start; slots; memory; stack_bytes; heap_space_bytes; scratch_bytes; mailbox;
           argument; mailbox_bytes; restart = _; needs } ->
      let base = Image.app_quota_size + (index * Image.process_class_size) in
      let put = put section ~base and put_bytes = put_wide section ~base in
      put Image.process_class_entry entry;
      put_bytes Image.process_class_stack_bytes stack_bytes;
      put_bytes Image.process_class_heap_space_bytes (Option.value heap_space_bytes ~default:0L);
      put_bytes Image.process_class_scratch_bytes scratch_bytes;
      put Image.process_class_start start;
      put Image.process_class_slots slots;
      put Image.process_class_needs (List.length needs);
      put Image.process_class_memory (Image.process_memory_info memory).id;
      Option.iter
        (fun { descriptor; registrations } ->
          put Image.process_class_mailbox (descriptor + 1);
          put Image.process_class_registrations registrations)
        mailbox;
      Option.iter (fun descriptor -> put Image.process_class_argument (descriptor + 1)) argument;
      put_bytes Image.process_class_mailbox_bytes mailbox_bytes)
    classes;
  List.iteri
    (fun index (class_index, { on_fault; on_exit; limit; window_ms }) ->
      let base = restarts_at + (index * Image.class_restart_size) in
      let put = put section ~base in
      put Image.class_restart_class class_index;
      put Image.class_restart_on_fault (Image.fault_policy_info on_fault).id;
      put Image.class_restart_on_exit (Image.exit_policy_info on_exit).id;
      put Image.class_restart_restart_limit limit;
      put_wide section ~base Image.class_restart_restart_window_ms window_ms)
    restarts;
  Option.iter (put section ~base:text_at Image.app_text_ring_bytes) text_ring_bytes;
  if settings <> [] then
    put section ~base:settings_at Image.app_settings_count (List.length settings);
  Bytes.blit_string names 0 section names_at (String.length names);
  Bytes.blit_string asked 0 section requests_at (String.length asked);
  let ends texts =
    snd
      (List.fold_left_map
         (fun at text ->
           let text_end = at + String.length text in
           (text_end, text_end))
         0 texts)
  in
  let name_ends = ends (List.map (fun { name; _ } -> name) needs) in
  List.iteri
    (fun index ({ kind; name = _; request = _ }, (name_end, request_end)) ->
      let base = needs_at + (index * Image.process_need_size) in
      Bytes.blit_string kind 0 section (base + Image.process_need_kind.offset)
        Image.process_need_kind.size;
      put section ~base Image.process_need_name_end name_end;
      put section ~base Image.process_need_request_end request_end)
    (List.combine needs (List.combine name_ends (ends requests)));
  Bytes.to_string section

(* The bytes of the section of [kind], or [None] for the optional kind,
   which the image leaves out. *)
let contents ~debug (sections : Code_sections.t) (shapes : Shape_section.t) (schemas : Schema_section.t)
    constants ~message_limit ~shared_heap ~text_ring_bytes ~settings classes
    (kind : Image.section_kind) =
  match kind with
  | Code -> Some sections.code_section
  | Functions -> Some sections.function_table
  | Shapes -> Some (shapes :> string)
  | Root_maps -> Some sections.root_map_table
  | Constants -> Some constants
  | Needs_quotas_and_process_classes ->
      Some (quota_section ~message_limit ~shared_heap ~text_ring_bytes ~settings classes)
  | Message_schemas -> Some (schemas :> string)
  | Debug_metadata -> debug

let aligned offset =
  (offset + Image.alignment - 1) / Image.alignment * Image.alignment

(* Each present section with the offset it starts at, and the end of the
   last one. *)
let placed present ~after =
  List.fold_left_map
    (fun at (kind, bytes) ->
      let start = aligned at in
      (start + String.length bytes, (kind, start, bytes)))
    after present

let header image ~total ~count ~classes ~text_ring_bytes ~settings =
  let features =
    (if settings = [] then 0 else Image.settings_feature)
    lor if text_ring_bytes = None then 0 else Image.text_feature
  in
  let put = put image ~base:0 in
  put_wide image ~base:0 Image.header_magic Image.magic;
  put Image.header_major Image.major_version;
  put Image.header_minor Image.minor_version;
  put Image.header_header_bytes Image.header_size;
  put Image.header_total_bytes total;
  put Image.header_required_features features;
  put Image.header_directory_offset Image.header_size;
  put Image.header_section_count count;
  put Image.header_cost_profile Image.cost_profile;
  put Image.header_process_class_count classes;
  put Image.header_import_abi Image.import_abi

(* The directory record of the section at [index], and the section's
   bytes copied to where the record says. *)
let section image index (kind, start, bytes) =
  let base = Image.header_size + (index * Image.directory_record_size) in
  let put = put image ~base in
  put Image.directory_record_kind (Image.section_kind_info kind).id;
  put Image.directory_record_flags 0;
  put Image.directory_record_offset start;
  put Image.directory_record_bytes (String.length bytes);
  Bytes.blit_string bytes 0 image start (String.length bytes)

let write ?debug sections shapes ~schemas ~constants ~message_limit ~shared_heap ~text_ring_bytes ~settings
    ~classes =
  let present =
    List.filter_map
      (fun kind ->
        Option.map
          (fun bytes -> (kind, bytes))
          (contents ~debug sections shapes schemas constants ~message_limit ~shared_heap ~text_ring_bytes
             ~settings classes kind))
      Image.section_kind_list
  in
  let count = List.length present in
  let directory_end =
    Image.header_size + (count * Image.directory_record_size)
  in
  let last_end, records = placed present ~after:directory_end in
  let total = aligned last_end in
  let image = Bytes.make total '\000' in
  header image ~total ~count ~classes:(List.length classes) ~text_ring_bytes ~settings;
  List.iteri (section image) records;
  put_word image ~base:0 Image.header_crc32 (crc32_of_bytes image);
  Bytes.to_string image
