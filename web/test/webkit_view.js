// SPDX-License-Identifier: BSD-2-Clause
//
// The WebKit of this Mac, in a view that another program drives:
//
//	osascript -l JavaScript webkit_view.js WIDTH HEIGHT PORT SCRIPT
//
// JavaScript for Automation, which macOS runs by itself.  What a page there asks
// for by HTTP goes to the proxy at PORT of this machine, but for what it asks of this very
// machine.  SCRIPT is run in each page
// before the page's own.  Each line of the input is one command as a list in JSON, its
// name first, and each is answered by one line: ["ok", VALUE] or ["failed", WHY].  The
// view ends with its input.  Keys and the pointer are events of the system, given to the
// view as a window gives them.  Nobody has to be logged in at the Mac's screen, where no
// window is shown.

ObjC.import("AppKit");
ObjC.import("WebKit");
ObjC.import("Network");
ObjC.bindFunction("nw_endpoint_create_host", ["id", ["char *", "char *"]]);
ObjC.bindFunction("nw_proxy_config_create_http_connect", ["id", ["id", "id"]]);

const [KEY_DOWN, KEY_UP, LEFT_DOWN, LEFT_UP] = [10, 11, 1, 2];
const [SHIFT, CONTROL] = [1 << 17, 1 << 18];
const MOST_MS = 20_000;
// The keys that are no letter: what each writes, and its number on the keyboard.
const KEYS = {
  Tab: ["\t", 48], Enter: ["\r", 36], Space: [" ", 49], Home: ["\uf729", 115], End: ["\uf72b", 119],
  ArrowDown: ["\uf701", 125], ArrowRight: ["\uf703", 124],
};

function run([width, height, port, script]) {
  const { NSDate, NSEvent, NSFileHandle, NSRunLoop } = $;
  $.NSApplication.sharedApplication.setActivationPolicy($.NSApplicationActivationPolicyProhibited);

  const configuration = $.WKWebViewConfiguration.alloc.init;
  const store = $.WKWebsiteDataStore.nonPersistentDataStore;
  store.proxyConfigurations = $([$.nw_proxy_config_create_http_connect($.nw_endpoint_create_host("127.0.0.1", port), $())]);
  configuration.websiteDataStore = store;
  // Tab goes to every control, as Safari has it when its setting asks for that.
  configuration.preferences.tabFocusesLinks = true;
  configuration.userContentController.addUserScript(
    $.WKUserScript.alloc.initWithSourceInjectionTimeForMainFrameOnly(script, $.WKUserScriptInjectionTimeAtDocumentStart, true));
  const frame = $.NSMakeRect(0, 0, Number(width), Number(height));
  const view = $.WKWebView.alloc.initWithFrameConfiguration(frame, configuration);
  const window = $.NSWindow.alloc.initWithContentRectStyleMaskBackingDefer(frame, $.NSWindowStyleMaskBorderless, $.NSBackingStoreBuffered, false);
  window.contentView = view;
  // Away from every screen, and yet a page that is seen: a hidden one pauses its board.
  view._setWindowOcclusionDetectionEnabled(false);
  window.setFrameOrigin($.NSMakePoint(-20000, -20000));
  window.orderFrontRegardless;
  window.makeFirstResponder(view);

  const input = NSFileHandle.fileHandleWithStandardInput;
  const waiting = [];
  let isOver = false;

  // The view does its own work on the run loop, and there the input is read as well.
  const turn = () => NSRunLoop.currentRunLoop.runModeBeforeDate($.NSDefaultRunLoopMode, NSDate.dateWithTimeIntervalSinceNow(0.05));
  function until(what, isDone) {
    const end = Date.now() + MOST_MS;
    while (!isDone()) {
      if (isOver || Date.now() > end) throw new Error(`never comes: ${what}`);
      turn();
    }
  }

  function ask(code) {
    let answer;
    view.evaluateJavaScriptCompletionHandler(code, (value, error) => {
      answer = error.isNil() ? { value: ObjC.deepUnwrap(value) } : { why: ObjC.unwrap(error.description) };
    });
    until("an answer of the page", () => answer !== undefined);
    if (answer.why !== undefined) throw new Error(answer.why);
    return answer.value;
  }

  // The keys and the pointer go to the page's own process, which has taken them once it
  // has answered.
  function key(kinds, name) {
    const [last, ...held] = name.split("+").reverse();
    const [plain, code] = KEYS[last] ?? [last, 0];
    const flags = (held.includes("Shift") ? SHIFT : 0) | (held.includes("Control") ? CONTROL : 0);
    const text = last === "Tab" && held.includes("Shift") ? "\u0019" : plain;
    for (const kind of kinds) {
      const event = NSEvent.keyEventWithTypeLocationModifierFlagsTimestampWindowNumberContextCharactersCharactersIgnoringModifiersIsARepeatKeyCode(
        kind, $.NSMakePoint(0, 0), flags, 0, window.windowNumber, $(), text, text, false, code);
      if (kind === KEY_DOWN) view.keyDown(event);
      else view.keyUp(event);
    }
    ask("0");
  }
  function pointer(kind, x, y) {
    const event = NSEvent.mouseEventWithTypeLocationModifierFlagsTimestampWindowNumberContextEventNumberClickCountPressure(
      kind, $.NSMakePoint(x, view.frame.size.height - y), 0, 0, window.windowNumber, $(), 0, 1, kind === LEFT_UP ? 0 : 1);
    if (kind === LEFT_DOWN) view.mouseDown(event);
    else view.mouseUp(event);
    ask("0");
  }

  const commands = {
    version: () => ObjC.unwrap($.NSBundle.bundleForClass($.WKWebView).objectForInfoDictionaryKey("CFBundleVersion")),
    begin(address) {
      view.loadRequest($.NSURLRequest.requestWithURL($.NSURL.URLWithString(address)));
    },
    open(address) {
      commands.begin(address);
      until("the page", () => !view.isLoading);
    },
    ask,
    press: (name) => key([KEY_DOWN, KEY_UP], name),
    hold: (name) => key([KEY_DOWN], name),
    release: (name) => key([KEY_UP], name),
    resize: (width, height) => window.setContentSize($.NSMakeSize(width, height)),
    down: (x, y) => pointer(LEFT_DOWN, x, y),
    up: (x, y) => pointer(LEFT_UP, x, y),
  };
  const say = (answer) => NSFileHandle.fileHandleWithStandardOutput.writeData(
    $(`${JSON.stringify(answer)}\n`).dataUsingEncoding($.NSUTF8StringEncoding));
  function obey(line) {
    try {
      const [name, ...words] = JSON.parse(line);
      say(["ok", commands[name](...words) ?? null]);
    } catch (error) {
      say(["failed", String(error)]);
    }
  }

  let rest = "";
  $.NSNotificationCenter.defaultCenter.addObserverForNameObjectQueueUsingBlock(
    $.NSFileHandleReadCompletionNotification, input, $(), (note) => {
      const data = note.userInfo.objectForKey($.NSFileHandleNotificationDataItem);
      if (Number(data.length) === 0) {
        isOver = true;
        return;
      }
      const lines = (rest + ObjC.unwrap($.NSString.alloc.initWithDataEncoding(data, $.NSUTF8StringEncoding))).split("\n");
      rest = lines.pop();
      waiting.push(...lines);
      input.readInBackgroundAndNotify;
    });
  input.readInBackgroundAndNotify;
  while (!isOver) {
    turn();
    while (waiting.length > 0) obey(waiting.shift());
  }
}
