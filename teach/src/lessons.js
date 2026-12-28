/* The eight lessons. say: what to do. after: what happened, shown when it sounded.
 * pads and keys: what is marked. chord, seq, hand, hands: what the page waits for. */
"use strict";
const { DIM, MIN, MAJ, SUS, P6, m7, M7, P9 } = PAD;
const LESSONS = [
  { title: "Bright and dark", ear: "Listen for the mood of the room. The key stays the same, but the light changes.", steps: [
    { say: "Hold the pad MAJ and play the key C.", pads: [MAJ], keys: [60], chord: [0, "maj"], after: "This is C major. To many ears it sounds open and bright." },
    { say: "Now hold MIN instead and play the same C.", pads: [MIN], keys: [60], chord: [0, "min"], after: "This is C minor. It has the same root, but it feels darker and more inward." },
    { say: "Go back and forth: MAJ, MIN, MAJ. Let each chord ring.", pads: [MAJ, MIN], keys: [60], seq: [[0, "maj"], [0, "min"], [0, "maj"]], after: "One pad changes the whole mood. Songs use this contrast all the time." },
    { say: "If the light of CHORD is on, press CHORD. Then play C, E and G together, with three fingers.", keys: [60, 64, 67], hand: [60, 64, 67], after: "The same bright chord, and this time you made it yourself." } ] },
  { title: "The one note", ear: "Listen for the note in the middle. The other two do not move.", steps: [
    { say: "Play C with the pad MAJ. Look at the three notes: C, E and G.", pads: [MAJ], keys: [60], chord: [0, "maj"], after: "C is the root. E lies in the middle. G is on top." },
    { say: "Play C with the pad MIN. Only one note is different.", pads: [MIN], keys: [60], chord: [0, "min"], after: "E fell to E\u266d, the very next key on its left. This is called a half step." },
    { say: "Now by hand. If the light of CHORD is on, press CHORD. Play C, E and G.", keys: [60, 64, 67], hand: [60, 64, 67], after: "Keep your fingers there. The next step needs only one of them." },
    { say: "Leave C and G where they are. Move your middle finger from E to E\u266d.", keys: [60, 63, 67], names: { 63: "E\u266d" }, hand: [60, 63, 67], after: "One finger moved by one key, and major became minor." },
    { say: "Try it in another place. Play A, C and E, then raise the C to C\u266f.", keys: [57, 60, 61, 64], names: { 61: "C\u266f" }, hands: [[57, 60, 64], [57, 61, 64]], labels: ["Am", "A"], after: "First A minor, then A major. The middle note decides, whatever the root is." } ] },
  { title: "A question and its answer", ear: "Listen for a small pull. The first chord leans, and the second one lets go.", steps: [
    { say: "Hold the pad SUS and play C. Let it ring.", pads: [SUS], keys: [60], chord: [0, "sus4"], after: "This chord is suspended. It is neither bright nor dark. It hangs in the air." },
    { say: "Change to the pad MAJ and play C again.", pads: [MAJ], keys: [60], chord: [0, "maj"], after: "F fell to E, by a half step. That small step is the feeling of arriving." },
    { say: "Try it on G. First SUS, then MAJ.", pads: [SUS, MAJ], keys: [55], seq: [[7, "sus4"], [7, "maj"]], after: "Now C fell to B. The same pull works from every root." },
    { say: "If the light of CHORD is on, press CHORD. By hand, play C, F and G. Then move only F down to E.", keys: [60, 64, 65, 67], hands: [[60, 65, 67], [60, 64, 67]], labels: ["Csus4", "C"], after: "You asked the question, and you gave the answer." } ] },
  { title: "Softer colours", ear: "Listen for the edges. A fourth note makes them softer.", steps: [
    { say: "Play C with the pad MAJ. This is the plain colour.", pads: [MAJ], keys: [60], chord: [0, "maj"], after: "Clear and simple. Keep it in your ear." },
    { say: "Now hold only the pad M7 and play C.", pads: [M7], keys: [60], chord: [0, "maj7"], after: "The new note is B, one half step below C. It turns bright into dreamy." },
    { say: "Hold MIN and play A. This is a plain minor chord.", pads: [MIN], keys: [57], chord: [9, "min"], after: "Dark and simple. The next step makes it warmer." },
    { say: "Hold MIN and m7 together and play A.", pads: [MIN, m7], keys: [57], chord: [9, "m7"], after: "The new note is G. The chord is still dark, but it is relaxed now." },
    { say: "If the light of CHORD is on, press CHORD. By hand, with four fingers: A, C, E and G.", keys: [57, 60, 64, 67], hand: [57, 60, 64, 67], after: "Look closely: C major hides inside this chord. C, E and G are its upper three notes." } ] },
  { title: "The way home", ear: "Listen for the wish to move on. Stop on G7 and wait a moment before you go home.", steps: [
    { say: "Play C with the pad MAJ. Call this place home.", pads: [MAJ], keys: [60], chord: [0, "maj"], after: "Nothing pulls here. You could stop at any time." },
    { say: "Hold only the pad m7 and play G. Wait and listen.", pads: [m7], keys: [55], chord: [7, "7"], after: "This is G7. It sounds unfinished. Do you hear where it wants to go?" },
    { say: "Go home: MAJ and C.", pads: [MAJ], keys: [60], chord: [0, "maj"], after: "That was the pull. A great many songs end with these two chords." },
    { say: "Here is the reason. If the light of CHORD is on, press CHORD. Play only B and F, then C and E.", keys: [59, 60, 64, 65], hands: [[59, 65], [60, 64]], labels: ["B F", "C E"], after: "B rises to C and F falls to E. Both move by just a half step, towards each other." },
    { say: "Now all of it by hand: G, B, D, F. Then C, E, G.", keys: [55, 59, 62, 65, 60, 64, 67], phase: [[55, 59, 62, 65], [60, 64, 67]], hands: [[55, 59, 62, 65], [60, 64, 67]], labels: ["G7", "C"], after: "Welcome home. You can take this road from many chords." } ] },
  { title: "Four chords, many songs", ear: "Listen to the four chords as one round. The end leads back to the beginning.", steps: [
    { say: "One finger and one pad: MIN and A. Then MAJ with F, C and G.", pads: [MIN, MAJ], keys: [57, 53, 60, 55], follow: true, seq: [[9, "min"], [5, "maj"], [0, "maj"], [7, "maj"]], after: "You have probably heard this round in many songs." },
    { say: "Play the round again. Count slowly to four on each chord.", pads: [MIN, MAJ], keys: [57, 53, 60, 55], follow: true, seq: [[9, "min"], [5, "maj"], [0, "maj"], [7, "maj"]], after: "A steady count matters more than speed." },
    { say: "Start in another place: C, G, A minor, F.", pads: [MIN, MAJ], keys: [57, 53, 60, 55], follow: true, seq: [[0, "maj"], [7, "maj"], [9, "min"], [5, "maj"]], after: "The same four chords. The round begins brighter now, because it begins at C." },
    { say: "If the light of CHORD is on, press CHORD. By hand, each chord with three fingers: A minor, F, C, G.", hands: [[57, 60, 64], [53, 57, 60], [60, 64, 67], [55, 59, 62]], labels: ["Am", "F", "C", "G"], follow: true, after: "Your hand had to jump. The next lesson shows an easier way." } ] },
  { title: "Small movements", ear: "Listen for a smooth line. The chords change, but your hand almost stays.", steps: [
    { say: "If the light of CHORD is on, press CHORD. By hand, play A, C and E. This is A minor.", hand: [57, 60, 64], after: "Stay here. The next chord is only one key away." },
    { say: "Keep A and C. Move only E up to F.", hand: [57, 60, 65], after: "This is F major. Its notes are F, A and C, in a different order." },
    { say: "Keep C. Move A down to G, and F down to E.", hand: [55, 60, 64], after: "This is C major, with G at the bottom." },
    { say: "Keep G. Move C down to B, and E down to D.", hand: [55, 59, 62], after: "This is G major. Every finger moved to a neighbour, or not at all." },
    { say: "Now the whole round, slowly: A minor, F, C, G.", hands: [[57, 60, 64], [57, 60, 65], [55, 60, 64], [55, 59, 62]], labels: ["Am", "F", "C", "G"], follow: true, after: "The same four chords as before, now smooth. Your keyboard does something similar when you use one finger and a pad." } ] },
  { title: "Your own four", ear: "Listen for what you like. There is no wrong answer here.", steps: [
    { say: "Start a rhythm. Press SEQ PLAY on the keyboard, or use the button here.", rhythm: true, after: "Let it run for the whole lesson. It gives your chords a floor to stand on." },
    { say: "Play four chords that you like. Use any key and any chord pad.", collect: true, after: "These four are yours now. The page keeps them in this lesson." },
    { say: "Play them again in this order, together with the rhythm.", own: true, after: "That is a piece of music. You made it." },
    { say: "Choose the first one and play it by hand, without a pad.", ownHand: true, after: "You know how to begin with one finger, and how to finish with your whole hand." } ] },
];

/* What each control does. [name, sentence, more] */
const TELL = {
  keys: ["The keys", "They play like a piano. While you hold a chord pad, one key plays a whole chord.", "The harder you press, the louder the note. The key you press is the root, the note that gives the chord its name."],
  p44: ["DIM", "Press it, then play a key: you get a diminished chord. It is tight and uneasy.", "With m7 it becomes softer. With 6 it becomes even more tense."],
  p45: ["MIN", "Press it, then play a key: you get a minor chord. It is darker and more inward.", "Add m7 for a warm and relaxed colour."],
  p46: ["MAJ", "Press it, then play a key: you get a major chord. It is bright and settled.", "Compare it with MIN on the same key. Only one note changes."],
  p47: ["SUS", "Press it, then play a key: you get a suspended chord. It hangs in the air and waits for an answer.", "Change to MAJ on the same key to give the answer."],
  p36: ["6", "Adds the sixth note above the root. The chord sounds friendly and at ease.", "Alone it gives a major chord. Together with MIN it gives a minor chord."],
  p37: ["m7", "Adds a small seventh. Alone, the chord becomes restless and pulls to another one.", "Together with MIN it becomes warm and relaxed."],
  p38: ["M7", "Adds a large seventh. The chord becomes soft and dreamy.", "It is one half step below the root."],
  p39: ["9", "Adds the ninth note above the root. The chord gets more air.", "Press it together with m7 or M7 for even richer chords."],
  p48: ["kick", "The big low drum. Hit it softly or hard."], p49: ["snare", "The bright drum that often comes on the second and the fourth beat."], p50: ["clap", "Hands that clap."], p51: ["hat", "The short tick of two closed cymbals. It keeps the time."],
  p40: ["open", "The same two cymbals, but open. The sound rings longer."], p41: ["tom", "A round drum, good for a run into the next bar."], p42: ["rim", "A dry click, like a stick on the edge of a drum.", "In the lessons it takes this page one step back."], p43: ["bell", "A small metal bell. It stands out, so use it sparingly.", "In the lessons it takes this page to the next step."],
  k1: ["K1", "The volume of the keyboard.", "The keyboard remembers it when you switch it off."],
  k2: ["K2", "Chooses the scale, for example Major or Locrian. Press SCALE to use it.", "After KNOB BANK it chooses the pattern of the arpeggio."],
  k3: ["K3", "Chooses the sound of the bass.", "After KNOB BANK it sets how fast the arpeggio runs."],
  k4: ["K4", "Chooses the sound of the chords.", "Every sound has a number. The two arrow buttons change the sound too. After KNOB BANK this knob sets how many octaves the arpeggio covers."],
  k5: ["K5", "Moves the notes of the chord to other places on the keyboard. The chord keeps its name.", "After KNOB BANK it sets the length of the arpeggio notes."],
  k6: ["K6", "Glide: each new note slides from the one before.", "After KNOB BANK it sets how slowly a sound begins."],
  k7: ["K7", "Chooses the base note of the scale.", "After KNOB BANK it sets how long a sound fades after you let go."],
  k8: ["K8", "The tempo of the rhythm and of the arpeggio.", "After KNOB BANK it chooses another set of drums."],
  f1: ["Fader 1", "The low-pass filter. At the top the sound is open and bright, and lower down it becomes dark.", "The faders are the effects that are switched on. This is how they are at the start. After FADER BANK this one sets how loud the chords are."], f2: ["Fader 2", "Chorus: it makes the sound wider and softer.", "After FADER BANK it sets how loud the bass is."],
  f3: ["Fader 3", "Delay: an echo that repeats what you play.", "After FADER BANK it sets how loud the drums are."], f4: ["Fader 4", "Reverb: how large the room sounds.", "If you switch on more effects on the FX page, FADER BANK leads to them."],
  b102: ["KNOB BANK", "Gives K2 to K8 a second set of jobs. Press it again to go back.", "The screen shows the new jobs for a moment. K1 always stays the volume."], b103: ["FADER BANK", "Gives the four faders the volumes of the chords, the bass and the drums. Press it again to go back.", "If more than four effects are on, the fifth and the sixth come first."],
  b104: ["Left arrow", "Goes back to the sound before this one. The screen shows its number."], b105: ["Right arrow", "Goes to the next sound. The screen shows its number.", "PATCH brings you back to the piano, sound 053."],
  b106: ["OCTAVE -", "Makes everything one octave lower."], b107: ["OCTAVE +", "Makes everything one octave higher."],
  b108: ["ARP", "Plays the notes of the chord one after another. Press it again to stop.", "This is called an arpeggio. After KNOB BANK, the knobs K2 to K5 change it."],
  b109: ["NOTE REPEAT", "While you hold it, the whole chord repeats in time.", "It also turns a running arpeggio into full, pulsing chords."],
  b110: ["SCALE", "Moves notes that do not fit into the musical key. A melody can hardly go wrong then.", "Press it again to switch it off. K2 chooses the scale, and K7 chooses its base note."],
  b111: ["CHORD", "With its light on, a chord pad stays on when you let it go. Press the same pad again to end it.", "With its light off, a chord pad works only while you hold it."],
  b112: ["GLOBE", "Opens the settings. You never need them just to play.", "The hardware check is on the last page there. PATCH leads out."],
  b113: ["BT", "Turns the keyboard into a controller for music software. It is silent then.", "Press it again to play. While the mode is on, this page makes the chords."],
  b114: ["PATCH", "Always brings you back to the start, from anywhere.", "Hold it for one second to play cats and dogs."],
  b115: ["PARA", "Opens the sound editor. It is there for exploring.", "In the sequencer it opens the track that you chose."], b116: ["FX", "Opens the page of the effects. It shows the fader of each effect. Press it again to close the page.", "Hold it for one second to switch all effects off or on."],
  b117: ["SEQ", "Opens the sequencer. Press SEQ REC there to record the keys and the drum pads together.", "Press SEQ again for the rhythms, and once more to go back."], b118: ["SEQ PLAY", "Starts the rhythm, or the pattern that you played last. Press it again to stop."],
  b119: ["SEQ REC", "Opens the round: eight steps that repeat what you play, and every key fits. Press it again to leave.", "In the sequencer it records the keys and the drum pads."],
  pitch: ["Pitch wheel", "Bends the notes up or down. It returns to the middle by itself.", "Small movements sound best."], mod: ["Mod wheel", "Makes the sound brighter. At the bottom it does nothing.", "It stays where you leave it."],
  pedal: ["Pedal", "Notes ring on while you hold the pedal down.", "It is a separate pedal. You do not need one."],
  screen: ["The screen", "Shows the chord that you play and its notes. The root has its own colour.", "You can play without looking at it."],
};
