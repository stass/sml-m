// sound: what a drawn board's loudspeaker plays, through the computer's own.  A browser lets a
// page make a sound once somebody has pressed something, so Run opens it, and only for a
// program whose board has a loudspeaker for it.

export type Sound = {
  // To be called in a press of Run: what the program plays from now on is heard.
  open(): void;
  // Plays the levels behind those before them.
  play(levels: Uint8Array): void;
  // The program has ended, and with it what of its sound is still to come.
  close(): void;
};

const A_SECOND = 16_000;
// How far behind the board a sound begins: a frame that comes so late leaves no gap in it.
const BEHIND_S = 0.1;
// Nothing came for so long: the board is silent.
const SILENT_MS = 250;
const LOUDNESS = 0.7;

// Tells each time the loudspeaker begins and ends to play, heard or not.
export function madeSound(tell: (plays: boolean) => void): Sound {
  let audio: AudioContext | undefined;
  let out: GainNode | undefined;
  // Where the next levels go, in the audio's time; before its begin while there were none.
  let next = -1;
  let silence: ReturnType<typeof setTimeout> | undefined;

  function becomeSilent(): void {
    clearTimeout(silence);
    if (silence !== undefined) tell(false);
    silence = undefined;
  }

  function hear(levels: Int16Array): void {
    if (audio === undefined || out === undefined || audio.state !== "running") return;
    if (next < audio.currentTime) next = Math.round((audio.currentTime + BEHIND_S) * A_SECOND) / A_SECOND;
    const buffer = audio.createBuffer(1, levels.length, A_SECOND);
    buffer.copyToChannel(Float32Array.from(levels, (level) => level / 32768), 0);
    const source = new AudioBufferSourceNode(audio, { buffer });
    source.connect(out);
    source.start(next);
    next += levels.length / A_SECOND;
  }

  function close(): void {
    becomeSilent();
    void audio?.close();
    audio = undefined;
    out = undefined;
  }

  return {
    open() {
      close();
      // A browser without sound runs the program all the same.
      try {
        audio = new AudioContext({ sampleRate: A_SECOND });
        out = new GainNode(audio, { gain: LOUDNESS });
        out.connect(audio.destination);
        void audio.resume();
      } catch {
        audio = undefined;
      }
      next = -1;
    },
    play(bytes) {
      hear(new Int16Array(bytes.slice().buffer));
      if (silence === undefined) tell(true);
      clearTimeout(silence);
      silence = setTimeout(becomeSilent, SILENT_MS);
    },
    close,
  };
}
