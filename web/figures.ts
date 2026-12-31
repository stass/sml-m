// figures: the three figures below the board, which show what a program does with
// parts that the board of the page has not.

// The figure of a distance: how far the thing stands from the sensor.
function madeSonar(byId: (id: string) => HTMLElement): void {
  const far = byId("far") as HTMLInputElement;
  const [echo, thing, distance] = ["echo", "thing", "distance"].map(byId) as [HTMLElement, HTMLElement, HTMLElement];
  const NEAREST = 78;
  const FARTHEST = 340;
  // Past here the number has more room before the thing than behind it.
  const MIDDLE = 210;

  function draw(): void {
    const share = (far.valueAsNumber - Number(far.min)) / (Number(far.max) - Number(far.min));
    const x = NEAREST + share * (FARTHEST - NEAREST);
    const half = 34 + share * 91;
    const before = x > MIDDLE;
    echo.setAttribute("d", `M62 91L${x} ${125 - half}V${125 + half}L62 159Z`);
    thing.setAttribute("x", String(x + 8));
    distance.setAttribute("x", String(before ? x - 10 : x + 44));
    distance.setAttribute("text-anchor", before ? "end" : "start");
    distance.textContent = `${far.value} mm`;
    far.setAttribute("aria-valuetext", distance.textContent);
  }
  far.addEventListener("input", draw);
  draw();
}

// The figure of a dimmed lamp: how long it is on in each of five times.
function madeLamp(byId: (id: string) => HTMLElement): void {
  const dim = byId("dim") as HTMLInputElement;
  const turns = [...byId("lamp").querySelectorAll(".on")];
  const TURN = 377 / turns.length;

  function draw(): void {
    turns.forEach((turn, i) => {
      turn.setAttribute("x", String(i * TURN));
      turn.setAttribute("width", String((dim.valueAsNumber / Number(dim.max)) * TURN));
    });
  }
  dim.addEventListener("input", draw);
  draw();
}

// The tune, played through the computer's speaker, and its bars, one dark while its
// note sounds.
function madeTune(byId: (id: string) => HTMLElement): void {
  const play = byId("play");
  const bars = [...byId("tune").querySelectorAll<SVGRectElement>("[data-hertz]")];
  const LOUDNESS = 0.05;
  const BETWEEN_S = 0.03;
  let ended: (() => void) | undefined;

  function sound(audio: AudioContext, hertz: number, from: number, to: number): void {
    const tone = new OscillatorNode(audio, { type: "square", frequency: hertz });
    const loudness = new GainNode(audio, { gain: LOUDNESS });
    loudness.gain.setValueAtTime(LOUDNESS, to - BETWEEN_S);
    loudness.gain.linearRampToValueAtTime(0, to - BETWEEN_S / 6);
    tone.connect(loudness).connect(audio.destination);
    tone.start(from);
    tone.stop(to);
  }

  function start(): void {
    const audio = new AudioContext();
    const began = audio.currentTime + BETWEEN_S;
    let at = 0;
    const timers = bars.map((bar) => {
      const [hertz, length] = [Number(bar.dataset["hertz"]), Number(bar.dataset["milliseconds"])];
      if (hertz > 0) sound(audio, hertz, began + at / 1000, began + (at + length) / 1000);
      const timer = setTimeout(() => bars.forEach((each) => each.classList.toggle("now", each === bar)), at);
      at += length;
      return timer;
    });
    timers.push(setTimeout(() => ended?.(), at));
    play.textContent = "Stop";
    ended = () => {
      ended = undefined;
      timers.forEach(clearTimeout);
      bars.forEach((bar) => bar.classList.remove("now"));
      play.textContent = "Play it";
      void audio.close();
    };
  }
  play.addEventListener("click", () => (ended === undefined ? start() : ended()));
}

export function madeFigures(byId: (id: string) => HTMLElement): void {
  madeSonar(byId);
  madeLamp(byId);
  madeTune(byId);
}
