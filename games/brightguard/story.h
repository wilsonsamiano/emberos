/* The story, chapter by chapter: what is said, and what has to happen before
 * the next scene. A character is always at one beat of it. The holder of the
 * world decides when a beat is over (sim.h); each player's own device plays
 * the scenes (tale.h). */
#ifndef VW_STORY_H
#define VW_STORY_H
#include "world.h"
#include "folk.h"

/* who speaks: a townsperson by number, or one of these */
enum { SP_TELL = 100, SP_YOU, SP_EDRIC, SP_WARDEN, SP_CREDITOR };
/* what goes with a line */
enum { LF_BELL = 1, LF_DARK = 2, LF_LIGHT = 4, LF_ASK = 8, LF_A = 16, LF_B = 32 };      /* LF_ASK: two answers, "one|other"; LF_A, LF_B: only after that one */
typedef struct { u8 who, fx; const char *s; } Line;       /* @ is the player's name */

static const Line S_ROAD[] = {
    {SP_TELL, LF_DARK, "The letter found you four hundred miles from here. Come to Lanternrest, it said. Come before the bell."},
    {SP_TELL, LF_DARK, "It was signed: Wren, Keeper of the Beacon. You have never met anyone called Wren."},
    {SP_TELL, 0, "You came anyway. Some handwriting you trust before you have read a word of it."},
    {SP_TELL, 0, "And here, at the end of the road: a town, a tower, and a light that burns in the middle of the day."},
    {SP_YOU, 0, "So somebody here knows my name. Best start with the one who signed."},
    {0, 0, NULL}};
static const Line S_LETTER[] = {
    {N_WREN, 0, "Careful on the steps, they're older than the town. You're new. People don't come here new."},
    {SP_YOU, 0, "You asked me to. This is your letter."},
    {N_WREN, 0, "My letter?"},
    {N_WREN, 0, "That is my hand. The long tail on the g, the ink too heavy at the start. I'd know it anywhere."},
    {N_WREN, 0, "I never wrote this."},
    {SP_YOU, 0, "It says to come before the bell. What bell?"},
    {N_WREN, 0, "There's no bell in Lanternrest. There hasn't been one since..."},
    {N_WREN, 0, "I was about to tell you a year. It was right there. Isn't that strange?"},
    {N_WREN, 0, "Ask Captain Ysolde. The Captain does the remembering for the whole town. And, @? Be gentle. The Captain looks away when people say \"north\"."},
    {0, 0, NULL}};
static const Line S_CAPTAIN[] = {
    {N_CAPTAIN, 0, "Another blade. Good. I have hoppers in the seed stores and boars on the road."},
    {SP_YOU, 0, "I was told to ask you about a bell."},
    {N_CAPTAIN, 0, "Who told you that?"},
    {SP_YOU, 0, "A letter did."},
    {N_CAPTAIN, 0, "Then I'll tell you what I'd tell the letter. The north road is closed. The Tollhouse is flooded. There is nothing out there but mist and water."},
    {N_CAPTAIN, 0, "I closed that road myself, seven years ago. I'd know."},
    {SP_YOU, 0, "I didn't ask about a tollhouse."},
    {N_CAPTAIN, 0, "...No. You didn't."},
    {N_CAPTAIN, 0, "If you must look at something, look at the waystone past the east gate. Put your hand on it. And when it turns out to be a stone, come back and do some honest work."},
    {0, 0, NULL}};
static const Line S_STONE[] = {
    {SP_TELL, 0, "The stone is warm. It hums, very low, like a cup that has just been struck."},
    {SP_TELL, LF_BELL | LF_DARK, "And then, from a long way off, down the stone and along the road, as if the whole fen were a speaking pipe: a bell."},
    {SP_EDRIC, 0, "...four hundred and eleven. Four hundred and twelve. And one on the road, with a hand on the stone. Hello!"},
    {SP_YOU, 0, "Who's there?"},
    {SP_EDRIC, 0, "Only the clerk. Please don't let go. We used to talk along the road like this, stone to stone, and it's been so quiet."},
    {SP_EDRIC, 0, "Let me look you up. Nothing declared. Nothing owing. How odd. In this book, everybody owes something."},
    {SP_TELL, 0, "The voice fades, like somebody walking away with a lamp. All around you, the beetles have stopped singing."},
    {SP_YOU, 0, "They were listening too."},
    {0, 0, NULL}};
static const Line S_TALLY[] = {
    {SP_TELL, 0, "You turn the last shell over. On the inside, small and neat, someone has drawn strokes in ink."},
    {SP_TELL, 0, "Four, and one across. Four, and one across. All the way round, shell after shell."},
    {SP_YOU, 0, "That isn't wear. That's somebody counting, and sending the count out the only way there was."},
    {SP_YOU, 0, "There's a smith who buys these by the sack. Let's see if anybody ever looked inside."},
    {0, 0, NULL}};
static const Line S_SMITH[] = {
    {N_SMITH, 0, "Shells! Set them down, I pay fair for... what have you done to these?"},
    {SP_YOU, 0, "They came like that."},
    {N_SMITH, 0, "Seven years I've been hammering these flat. I never once turned one over. Seven years."},
    {N_SMITH, 0, "I know this hand. Strokes that straight, all leaning the one way. He used to come in for pen nibs. Wanted them finer than I could make them."},
    {N_SMITH, 0, "Edric. The toll clerk. Nice lad, ink to the elbows, and honest as a plumb line. Kept beetles in the cellar and gave them names."},
    {SP_YOU, 0, "Where is he now?"},
    {N_SMITH, 0, "Still at the Tollhouse, by the look of this. And we all thought he'd moved away. Seven years!"},
    {N_SMITH, 0, "Don't go asking the Captain about Edric. Ask Old Tam. Nobody paid that toll more often than Tam."},
    {0, 0, NULL}};
static const Line S_TOLL[] = {
    {N_TAM, 0, "Every trade I ever had, I'll teach you. But you're not here for a trade. You've a question sitting on your face."},
    {SP_YOU, 0, "What did the toll cost?"},
    {N_TAM, 0, "Not coin. Everyone thinks coin. You crossed the fen, and you paid an hour."},
    {SP_YOU, 0, "An hour of waiting?"},
    {N_TAM, 0, "An hour of remembering. The clerk wrote it down, the Warden rang his bell, and you walked out the far side with one good hour gone clean out of your head."},
    {N_TAM, 0, "They said the Beacon needed it. An hour each, they said, or the light goes out. So we paid, and we were glad to."},
    {N_TAM, 0, "I was a carter. There and back, twice a day, ten years. Ask me about my wedding."},
    {SP_YOU, 0, "How was your wedding?"},
    {N_TAM, 0, "I'm told it was lovely."},
    {N_TAM, 0, "Nobody has paid for seven years. And look up. Still burning! So ask yourself if that light ever needed paying at all."},
    {N_TAM, 0, "Then go and look at the wisps across the river. Look closely. I've a notion what they are."},
    {0, 0, NULL}};
static const Line S_HOUR[] = {
    {SP_TELL, 0, "The last wisp doesn't fly off. It settles in your palm, the size of a plum stone, and it isn't cold at all."},
    {SP_TELL, LF_LIGHT, "It smells of bread. There is a kitchen in it, and rain on a roof, and a small girl laughing at something a dog has done."},
    {SP_YOU, 0, "This is an hour. Somebody's whole hour."},
    {SP_TELL, 0, "Then it says a name, the way you would call someone in to supper. Wren."},
    {0, 0, NULL}};
static const Line S_SUPPER[] = {
    {N_WREN, 0, "You've got something in your hand."},
    {SP_YOU, 0, "It was calling for you."},
    {SP_TELL, LF_LIGHT, "The light goes to Wren the way a cat goes to its own door."},
    {N_WREN, 0, "Oh. There was a dog. He had one white foot, and he was called... he was called Button."},
    {N_WREN, 0, "That's mine. I remember that. And this morning I didn't."},
    {SP_YOU, 0, "What's the first thing you remember? Before today."},
    {N_WREN, 0, "The Beacon. Being cold. Somebody's coat round me, a soldier's coat, far too big. I must have been eleven or twelve."},
    {N_WREN, 0, "I always thought everybody's life began like that. With a coat."},
    {N_WREN, 0, "@. Whose coat was it?"},
    {0, 0, NULL}};
static const Line S_GATE[] = {
    {N_CAPTAIN, 0, "If this is about the bell..."},
    {SP_YOU, 0, "It's about a coat."},
    {SP_TELL, 0, "Captain Ysolde sits down on the stones. You have the feeling that nobody in Lanternrest has ever seen that."},
    {N_CAPTAIN, 0, "The river came up in one night. I had the floodgate at the Tollhouse. If the water got past it, it had the fen, and then it had the town."},
    {N_CAPTAIN, 0, "So I shut it, and the town stayed dry. And the mist came down on the far side, and it has never lifted."},
    {N_CAPTAIN, 0, "My brother was in there, finishing his page. Edric never could leave a page. I saw his lamp in the top window, safe and dry. I could see it!"},
    {N_CAPTAIN, 0, "I rowed out every day for a year. The mist turns you round. You row straight, and you come home. And then I stopped rowing."},
    {N_CAPTAIN, 0, "In the morning there was one girl on this side. Wet through, and she couldn't tell us her name. We read it off a tag in her collar. I gave her my coat."},
    {N_CAPTAIN, 0, "I told the town the Tollhouse was empty, because I was ashamed. I told Wren nothing at all. For seven years I've been meaning to."},
    {SP_YOU, 0, "Edric is still counting. I heard him."},
    {N_CAPTAIN, 0, "...He's well? You heard him?"},
    {N_CAPTAIN, 0, "Then go and tell him he can come home. Over the bridge, then north and east. The mist can't turn you, I think. Don't go alone. And, @... tell him I'm sorry."},
    {0, 0, NULL}};
static const Line S_EDRIC[] = {
    {SP_EDRIC, 0, "Nine hundred and six. Nine hundred and seven. And you! Nothing owing. I hoped you'd come."},
    {SP_YOU, 0, "Edric. Your sister sent me. She says you can come home. She says she's sorry."},
    {SP_EDRIC, 0, "Sorry? She saved the town! Is she well? Does she eat? She forgets to, when she's sorry about something."},
    {SP_EDRIC, 0, "I can't leave yet. Nine hundred and seven hours, and every one belongs to somebody. I've kept count, so that I could give them back."},
    {SP_EDRIC, 0, "It was never right, you see. The Beacon was here before the Tollhouse. It was a gift. It was free to everyone, and somebody put a gate in front of it and sold tickets."},
    {SP_EDRIC, 0, "On the night of the flood a family came to the door with nothing left to pay. And a girl stood up and said, take mine. Take all of it. Let them through."},
    {SP_YOU, 0, "Wren."},
    {SP_EDRIC, 0, "Eleven years old. The Warden should have said no. So should I. It's the only line in this book I'm ashamed of."},
    {SP_YOU, 0, "The letter was in her handwriting."},
    {SP_EDRIC, 0, "In mine! She learned her letters at this desk. I couldn't sign it, nobody out there remembered I was here. So I signed for her, put it in the post bag, and put the bag in the river."},
    {SP_EDRIC, 0, "The Warden's a good man, but he is so afraid the light will go out. He has begun to take what isn't owed. Names. Dogs. He can't hear me any more."},
    {SP_EDRIC, 0, "But he can take nothing from you. So he'll have to listen. Please. Make him put it down."},
    {0, 0, NULL}};
static const Line S_WARDEN[] = {
    {SP_TELL, 0, "The Warden goes down on one knee, slowly, like a tired man at the end of a long day."},
    {SP_WARDEN, 0, "Paid?"},
    {SP_YOU, 0, "Nobody has paid for seven years. Come to the window. Look."},
    {SP_TELL, LF_LIGHT, "He looks. Far off across the fen, small and gold and perfectly steady, the Beacon is burning."},
    {SP_WARDEN, 0, "It's... still lit."},
    {SP_YOU, 0, "It always was. It was never for sale. You can put it down."},
    {SP_WARDEN, 0, "All those hours. All those people. I thought I was keeping it safe."},
    {SP_EDRIC, 0, "I have them all here, Warden. Nine hundred and seven, and never one lost. Shall we give them back?"},
    {SP_WARDEN, 0, "Yes. Oh, yes. Please."},
    {SP_TELL, LF_BELL | LF_LIGHT, "Edric opens the book, and the hours go up out of it like birds, over the water and home. Behind them the mist begins to lift."},
    {SP_TELL, 0, "The bell rolls to your feet."},
    {SP_YOU, LF_ASK, "Take up the bell|Let it lie"},
    {SP_YOU, LF_A, "I'll keep it. A bell can call people in to supper, too."},
    {SP_WARDEN, LF_A, "I should like to hear that."},
    {SP_YOU, LF_B, "Leave it. Nobody needs to be called to pay again."},
    {SP_WARDEN, LF_B, "No. Nobody ever again."},
    {SP_TELL, 0, "He lifts off the great helm. Under all that iron there is an old man with kind eyes, blinking in the daylight."},
    {SP_EDRIC, 0, "I've finished my page. @, would you walk back with us? I'd like to see my sister."},
    {0, 0, NULL}};
static const Line S_LIGHT[] = {
    {N_WREN, 0, "You're back! The Beacon changed while you were gone. It was gold all my life, and now look at it."},
    {SP_TELL, LF_LIGHT, "High on the tower, the flame has turned the clear white of early morning."},
    {SP_TELL, 0, "All over Lanternrest people are stopping in the street, with a hand to the mouth, remembering. Old Tam is telling everyone who'll listen about his wedding."},
    {SP_TELL, 0, "Edric comes up the steps, ink to the elbows. Captain Ysolde takes one look, drops her helmet, and runs."},
    {N_CAPTAIN, 0, "You're thin. You're so thin. I stopped rowing, Edric. I'm sorry. I stopped."},
    {SP_YOU, 0, "He forgave you before I'd finished the sentence. I was there."},
    {N_CAPTAIN, 0, "Wren, I have something to tell you as well, and I'm seven years late with it. It starts with a coat."},
    {SP_TELL, 0, "They talk until the lamps are lit. Nobody asks you to go, so you stay, and look north, where the road is open now."},
    {SP_TELL, LF_A, "The bell is in your pack. In the morning you mean to hang it by the inn, and ring it for supper."},
    {SP_TELL, LF_B, "Somewhere out on the fen, the frogs have found the old bell. By the sound of it, they're pleased."},
    {N_WREN, 0, "@? How many beacons are there?"},
    {SP_YOU, 0, "One. This one. Why?"},
    {SP_TELL, LF_BELL, "Wren points. On the dark edge of the hills, where no map has a town, somebody has just lit a second light."},
    {SP_TELL, 0, "End of Chapter One: The Letter."},
    {0, 0, NULL}};

#include "second.h"

/* a scene plays at once, when you talk to someone, when you reach a place, or when enough monsters are down */
enum { BT_NOW, BT_TALK, BT_PLACE, BT_KILL };
enum { MO_PLAIN, MO_STILL, MO_DEEP, MO_BRIGHT };         /* the music under it */
typedef struct { const char *title, *goal; const Line *scene; u8 how, what, need, lvl, zone, x, y, mood, item; int marks, xp; } Beat;     /* goal: what to do to get to this scene; lvl: when it is a fair fight */
static const Beat STORY[] = {
    {"The Road In", "Go to Lanternrest", S_ROAD, BT_NOW, 0, 0, 1, Z_TOWN, 0, 0, MO_STILL, 0, 0, 0},
    {"The Letter", "Speak with Wren, by the Beacon", S_LETTER, BT_TALK, N_WREN, 0, 1, Z_TOWN, 0, 0, MO_PLAIN, 0, 20, 60},
    {"What the Captain Closed", "Ask Captain Ysolde about the bell", S_CAPTAIN, BT_TALK, N_CAPTAIN, 0, 1, Z_TOWN, 0, 0, MO_PLAIN, 0, 20, 60},
    {"Nothing Owing", "Touch the waystone past the east gate", S_STONE, BT_PLACE, 0, 0, 1, Z_FEN, 12, 54, MO_DEEP, 0, 30, 120},
    {"Tallies", "Defeat fen beetles, and look closely", S_TALLY, BT_KILL, M_BEETLE, 3, 3, Z_FEN, 36, 20, MO_STILL, 0, 40, 200},
    {"Seven Years of Shells", "Show the shells to Bram the smith", S_SMITH, BT_TALK, N_SMITH, 0, 3, Z_ROOMS, 0, 0, MO_PLAIN, 0, 60, 120},
    {"What It Cost", "Ask Old Tam about the toll", S_TOLL, BT_TALK, N_TAM, 0, 3, Z_ROOMS, 0, 0, MO_STILL, 0, 0, 160},
    {"Somebody's Hour", "Catch wisps across the river", S_HOUR, BT_KILL, M_WISP, 4, 7, Z_FEN, 113, 81, MO_STILL, 0, 80, 400},
    {"Called In to Supper", "Take the light to Wren", S_SUPPER, BT_TALK, N_WREN, 0, 7, Z_TOWN, 0, 0, MO_STILL, 0, 0, 200},
    {"The Coat", "Ask Captain Ysolde whose coat it was", S_GATE, BT_TALK, N_CAPTAIN, 0, 7, Z_TOWN, 0, 0, MO_STILL, 0, 100, 250},
    {"A Clean Page", "Find the inner waystone in the Tollhouse", S_EDRIC, BT_PLACE, 0, 0, 9, Z_TOLL, 104, 73, MO_DEEP, 0, 150, 600},
    {"Still Lit", "Stop the Toll Warden, with friends", S_WARDEN, BT_KILL, M_WARDEN, 1, 11, Z_TOLL, 115, 24, MO_DEEP, 0, 300, 1000},
    {"The Second Light", "Return to Wren, by the Beacon", S_LIGHT, BT_TALK, N_WREN, 0, 11, Z_TOWN, 0, 0, MO_BRIGHT, I_LANTERN, 500, 1500},
    {"Nine Winters", "Ask Captain Ysolde about the light", S_BOOK, BT_TALK, N_CAPTAIN, 0, 11, Z_TOWN, 0, 0, MO_STILL, 0, 100, 400},
    {"One Cup Too Many", "Speak with Maud on Harrowdown", S_CUPS, BT_TALK, N_MAUD, 0, 11, Z_DOWN, 0, 0, MO_PLAIN, 0, 150, 500},
    {"The Swept Road", "Follow the road north into the snow", S_SNOW, BT_PLACE, 0, 0, 12, Z_FELL, 87, 138, MO_DEEP, 0, 150, 600},
    {"Keeper of the Second Light", "Find whoever keeps the second light", S_KEEPER, BT_TALK, N_ALDITH, 0, 12, Z_FELL, 0, 0, MO_STILL, 0, 0, 500},
    {"Gone Out", "Break the ice off the lampless in the woods", S_LAMPS, BT_KILL, M_LAMPLESS, 3, 13, Z_FELL, 49, 102, MO_STILL, 0, 250, 1200},
    {"The Ninth Rider", "Bring Joss the lamp oil", S_JOSS, BT_TALK, N_JOSS, 0, 13, Z_ROOMS, 0, 0, MO_PLAIN, 0, 200, 500},
    {"Carried", "Ask Aldith why you owe nothing", S_CARRIED, BT_TALK, N_ALDITH, 0, 13, Z_FELL, 0, 0, MO_STILL, 0, 0, 800},
    {"The Counting Room", "Find the inner waystone in the Tollhouse", S_DOOR, BT_PLACE, 0, 0, 13, Z_TOLL, 104, 73, MO_DEEP, 0, 250, 900},
    {"The Long Tail on the G", "Speak with Wren, by the Beacon", S_HAND, BT_TALK, N_WREN, 0, 13, Z_TOWN, 0, 0, MO_STILL, 0, 200, 800},
    {"Out Loud", "Tell the lampless who they are", S_NAMES, BT_KILL, M_LAMPLESS, 5, 14, Z_FELL, 128, 84, MO_BRIGHT, 0, 400, 1800},
    {"The Creditor", "Defeat the Creditor, with friends", S_SCALES, BT_KILL, M_CREDITOR, 1, 15, Z_FELL, 142, 29, MO_DEEP, 0, 800, 3000},
    {"Eleven Cups", "Return to Aldith, by the second light", S_HOME, BT_TALK, N_ALDITH, 0, 15, Z_FELL, 0, 0, MO_BRIGHT, I_CARRIED, 1200, 4000},
};
#define CHAPTER_TWO 13                                   /* the beat it starts with */
#define NBEATS ((int)(sizeof STORY / sizeof *STORY))
#define STORY_ASKED 11                                   /* the beat with an answer that is kept */
/* where the next scene is, in pixels */
static inline void beat_spot(const Beat *b, float *x, float *y) { if (b->how == BT_TALK) { *x = NPCS[b->what].x * TILE + 8; *y = NPCS[b->what].y * TILE + 12; } else { int tx = b->x, ty = b->y; grow_at(b->zone, &tx, &ty); *x = tx * TILE + 8; *y = ty * TILE + 13; } }
#endif
