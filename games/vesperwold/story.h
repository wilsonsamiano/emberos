/* The story, chapter by chapter: what is said, and what has to happen before
 * the next scene. A character is always at one beat of it. The holder of the
 * world decides when a beat is over (sim.h); each player's own device plays
 * the scenes (tale.h). */
#ifndef VW_STORY_H
#define VW_STORY_H
#include "world.h"

/* who speaks: a townsperson by number, or one of these */
enum { SP_TELL = 20, SP_YOU, SP_EDRIC, SP_WARDEN, SP_CREDITOR };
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
    {N_WREN, 0, "Ask Captain Ysolde. The Captain does the remembering for the whole town. And, @? Don't show that letter to anyone who looks afraid of it."},
    {0, 0, NULL}};
static const Line S_CAPTAIN[] = {
    {N_CAPTAIN, 0, "Another blade. Good. I have hoppers in the seed stores and boars on the road."},
    {SP_YOU, 0, "I was told to ask you about a bell."},
    {N_CAPTAIN, 0, "Who told you that?"},
    {SP_YOU, 0, "A letter did."},
    {N_CAPTAIN, 0, "Then I'll tell you what I'd tell the letter. The north road is closed. The Tollhouse is drowned. There is nothing under the fen but water."},
    {N_CAPTAIN, 0, "I closed that road myself, seven years ago. I'd know."},
    {SP_YOU, 0, "I didn't ask about a tollhouse."},
    {N_CAPTAIN, 0, "...No. You didn't."},
    {N_CAPTAIN, 0, "If you must look at something, look at the waystone past the east gate. Put your hand on it. And when it turns out to be a stone, come back and do some honest work."},
    {0, 0, NULL}};
static const Line S_STONE[] = {
    {SP_TELL, 0, "The stone is warm. It hums, very low, like a cup that has just been struck."},
    {SP_TELL, LF_BELL | LF_DARK, "And then, from under the fen, from under the road, from under your own feet: a bell."},
    {SP_EDRIC, LF_DARK, "...four hundred and eleven. Four hundred and twelve. And one on the road, with a hand on the stone."},
    {SP_YOU, LF_DARK, "Who's there?"},
    {SP_EDRIC, LF_DARK, "Please don't move. I lose count when people move."},
    {SP_EDRIC, LF_DARK, "Nothing declared. Nothing owing. How odd. Everybody owes something."},
    {SP_TELL, 0, "The voice goes out like a candle. All around you, the beetles have stopped singing."},
    {SP_YOU, 0, "They were listening too."},
    {0, 0, NULL}};
static const Line S_TALLY[] = {
    {SP_TELL, 0, "You turn the last shell over. On the inside, where no tool could have reached, someone has scratched small, neat strokes."},
    {SP_TELL, 0, "Four, and one across. Four, and one across. All the way round, shell after shell."},
    {SP_YOU, 0, "That isn't wear. That's somebody counting."},
    {SP_YOU, 0, "There's a smith who buys these by the sack. Let's see if anybody ever looked inside."},
    {0, 0, NULL}};
static const Line S_SMITH[] = {
    {N_SMITH, 0, "Shells! Set them down, I pay fair for... what have you done to these?"},
    {SP_YOU, 0, "They came like that."},
    {N_SMITH, 0, "Seven years I've been hammering these flat. I never once turned one over. Seven years."},
    {N_SMITH, 0, "I know this hand. Strokes that straight, all leaning the one way. He used to come in for pen nibs. Wanted them finer than I could make them."},
    {N_SMITH, 0, "Edric. The toll clerk. Nice lad, ink to the elbows. He could tell you what you'd paid at the Tollhouse on any day of your life."},
    {SP_YOU, 0, "Where is he now?"},
    {N_SMITH, 0, "Where's the Tollhouse now? Same answer."},
    {N_SMITH, 0, "Don't go asking the Captain about Edric. Ask Old Tam. Nobody paid that toll more often than Tam."},
    {0, 0, NULL}};
static const Line S_TOLL[] = {
    {N_TAM, 0, "Every trade I ever had, I'll teach you. But you're not here for a trade. You've a question sitting on your face."},
    {SP_YOU, 0, "What did the toll cost?"},
    {N_TAM, 0, "Not coin. Everyone thinks coin. You crossed the fen, and you paid an hour."},
    {SP_YOU, 0, "An hour of waiting?"},
    {N_TAM, 0, "An hour of you. The clerk wrote it down, the Warden rang the bell, and you walked out the far side with one less than you were born with."},
    {N_TAM, 0, "Nobody missed it. One hour! And the Beacon burned on them. Every hour paid kept the dusk off this town for one more night."},
    {N_TAM, 0, "I was a carter. There and back, twice a day, good money. How old would you say I am?"},
    {SP_YOU, 0, "..."},
    {N_TAM, 0, "Go on. It doesn't sting any more."},
    {N_TAM, 0, "I'm thirty-four."},
    {N_TAM, 0, "Nobody has paid for seven years. So ask yourself what that light up there is burning. Then go and look at the wisps across the river. Look closely."},
    {0, 0, NULL}};
static const Line S_HOUR[] = {
    {SP_TELL, 0, "The last wisp doesn't go out. It settles in your palm, the size of a plum stone, and it isn't cold at all."},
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
    {N_CAPTAIN, 0, "The river came up in one night. I had the gate at the Tollhouse. If the water got past it, it had the fen, and then it had the town."},
    {N_CAPTAIN, 0, "There were people still inside. Travellers. Clerks. My brother was in there, finishing his page. Edric never could leave a page."},
    {N_CAPTAIN, LF_DARK, "I counted to a hundred, and I shut it, and I held it shut. I could hear them for longer than you'd think."},
    {N_CAPTAIN, 0, "In the morning there was one girl on this side. Wet through. Not a word in her, not even her name. We read it off a tag in her collar."},
    {N_CAPTAIN, 0, "I told the town the Tollhouse was empty. I told Wren nothing at all. For seven years I've been meaning to."},
    {SP_YOU, 0, "Edric is still counting. I heard him."},
    {N_CAPTAIN, 0, "..."},
    {N_CAPTAIN, 0, "Then go down there and tell him he can stop. Over the bridge, then north and east. Don't go alone. And, @... tell him I counted too."},
    {0, 0, NULL}};
static const Line S_EDRIC[] = {
    {SP_EDRIC, 0, "Nine hundred and six. Nine hundred and seven. And you. Nothing owing. I wondered when you'd come."},
    {SP_YOU, 0, "Edric. Your sister sent me. She says you can stop."},
    {SP_EDRIC, 0, "Is she well? Does she eat? She forgets to, when she's sorry about something."},
    {SP_EDRIC, 0, "I can't stop. When I stop, the door opens. It was never a tax, you see. It was a weight."},
    {SP_EDRIC, LF_DARK, "There's a door under this house, and something very old leaning on the other side of it. Every hour paid leans back."},
    {SP_EDRIC, LF_DARK, "The night of the flood there weren't enough. So a girl put down everything she had. All the years behind her, and some of the ones in front."},
    {SP_YOU, 0, "Wren."},
    {SP_EDRIC, 0, "Paid in full. It's the only line in the book I never wanted to write. And with those years came her hand. The writing, I mean. A grown woman's hand."},
    {SP_YOU, 0, "You wrote the letter."},
    {SP_EDRIC, 0, "The weight is nearly gone, and the Warden has begun to take what isn't owed. Names. Dogs. He was a good man. He has been holding that door too long."},
    {SP_EDRIC, 0, "It needs somebody he can take nothing from. I looked through every name in the book. Then I went looking for one that wasn't in it."},
    {SP_EDRIC, 0, "Please. Make him put it down."},
    {0, 0, NULL}};
static const Line S_WARDEN[] = {
    {SP_TELL, 0, "The Warden goes down on one knee, slowly, like a house deciding to fall."},
    {SP_WARDEN, 0, "Paid?"},
    {SP_YOU, 0, "Paid. All of it. You can put it down."},
    {SP_WARDEN, 0, "Were there... many?"},
    {SP_EDRIC, 0, "Nine hundred and seven, Warden, and never one lost. It's a clean book."},
    {SP_WARDEN, 0, "Good. That's good."},
    {SP_WARDEN, 0, "Who keeps the door?"},
    {SP_TELL, LF_BELL | LF_DARK, "The bell rolls to your feet. Behind the far wall, for the first time in seven years, something notices that nobody is leaning."},
    {SP_YOU, LF_ASK | LF_DARK, "Take up the bell|Let it lie"},
    {SP_YOU, LF_A, "I do. Until somebody finds a better way than this."},
    {SP_WARDEN, LF_A, "Then it's... kept."},
    {SP_YOU, LF_B, "Nobody should have to. We'll find another way."},
    {SP_WARDEN, LF_B, "Nobody ever... said that... before."},
    {SP_TELL, 0, "The great helm tips forward. It is empty, and by the look of it, it has been for a long time."},
    {SP_EDRIC, 0, "I can hear water. Ordinary water. @, tell my sister I finished the page."},
    {0, 0, NULL}};
static const Line S_LIGHT[] = {
    {N_WREN, 0, "You're back. The Beacon changed while you were gone. It was gold all my life, and now look at it."},
    {SP_TELL, LF_LIGHT, "High on the tower, the flame has turned the clear white of early morning."},
    {N_CAPTAIN, 0, "Those were the last of the old hours. Edric let them go."},
    {SP_YOU, 0, "He finished the page. He said to tell you."},
    {N_CAPTAIN, 0, "He would. Wren, I have something to tell you, and I'm seven years late with it. It starts with a coat."},
    {SP_TELL, LF_DARK, "They talk until the lamps are lit. Nobody asks you to go, so you stay, and look north, where the road is open now."},
    {SP_TELL, LF_A | LF_DARK, "The bell is heavy in your pack. It hasn't rung. It is only warm, the way the stone was."},
    {SP_TELL, LF_B | LF_DARK, "Far off, under the fen, something tries a door. Gently, like a guest who isn't sure of the house."},
    {N_WREN, 0, "@? How many beacons are there?"},
    {SP_YOU, 0, "One. This one. Why?"},
    {SP_TELL, LF_BELL | LF_DARK, "Wren points. On the black edge of the hills, where no map has a town, somebody has just lit a second light."},
    {SP_TELL, LF_DARK, "End of Chapter One: The Letter."},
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
    {"Nothing Owing", "Touch the waystone past the east gate", S_STONE, BT_PLACE, 0, 0, 1, Z_FEN, 8, 37, MO_DEEP, 0, 30, 120},
    {"Tallies", "Defeat fen beetles, and look closely", S_TALLY, BT_KILL, M_BEETLE, 3, 3, Z_FEN, 25, 14, MO_STILL, 0, 40, 200},
    {"Seven Years of Shells", "Show the shells to Bram the smith", S_SMITH, BT_TALK, N_SMITH, 0, 3, Z_TOWN, 0, 0, MO_PLAIN, 0, 60, 120},
    {"What It Cost", "Ask Old Tam about the toll", S_TOLL, BT_TALK, N_TAM, 0, 3, Z_TOWN, 0, 0, MO_STILL, 0, 0, 160},
    {"Somebody's Hour", "Put out wisps across the river", S_HOUR, BT_KILL, M_WISP, 4, 7, Z_FEN, 78, 56, MO_STILL, 0, 80, 400},
    {"Called In to Supper", "Take the light to Wren", S_SUPPER, BT_TALK, N_WREN, 0, 7, Z_TOWN, 0, 0, MO_STILL, 0, 0, 200},
    {"The Coat", "Ask Captain Ysolde whose coat it was", S_GATE, BT_TALK, N_CAPTAIN, 0, 7, Z_TOWN, 0, 0, MO_STILL, 0, 100, 250},
    {"A Clean Page", "Find the inner waystone in the Tollhouse", S_EDRIC, BT_PLACE, 0, 0, 9, Z_TOLL, 45, 32, MO_DEEP, 0, 150, 600},
    {"Who Keeps the Door", "Defeat the Toll Warden, with friends", S_WARDEN, BT_KILL, M_WARDEN, 1, 11, Z_TOLL, 49, 13, MO_DEEP, 0, 300, 1000},
    {"The Second Light", "Return to Wren, by the Beacon", S_LIGHT, BT_TALK, N_WREN, 0, 11, Z_TOWN, 0, 0, MO_BRIGHT, I_LANTERN, 500, 1500},
    {"Nine Winters", "Ask Captain Ysolde about the light", S_BOOK, BT_TALK, N_CAPTAIN, 0, 11, Z_TOWN, 0, 0, MO_STILL, 0, 100, 400},
    {"One Cup Too Many", "Speak with Maud on Harrowdown", S_CUPS, BT_TALK, N_MAUD, 0, 11, Z_DOWN, 0, 0, MO_PLAIN, 0, 150, 500},
    {"The Swept Road", "Follow the road north into the snow", S_SNOW, BT_PLACE, 0, 0, 12, Z_FELL, 60, 95, MO_DEEP, 0, 150, 600},
    {"Keeper of the Second Light", "Find whoever keeps the second light", S_KEEPER, BT_TALK, N_ALDITH, 0, 12, Z_FELL, 0, 0, MO_STILL, 0, 0, 500},
    {"Gone Out", "Stop the lampless in the woods", S_LAMPS, BT_KILL, M_LAMPLESS, 3, 13, Z_FELL, 34, 70, MO_STILL, 0, 250, 1200},
    {"The Ninth Rider", "Bring Joss the lamp oil", S_JOSS, BT_TALK, N_JOSS, 0, 13, Z_FELL, 0, 0, MO_PLAIN, 0, 200, 500},
    {"Carried", "Ask Aldith why you owe nothing", S_CARRIED, BT_TALK, N_ALDITH, 0, 13, Z_FELL, 0, 0, MO_STILL, 0, 0, 800},
    {"The Width of a Hand", "Find the inner waystone in the Tollhouse", S_DOOR, BT_PLACE, 0, 0, 13, Z_TOLL, 45, 32, MO_DEEP, 0, 250, 900},
    {"The Long Tail on the G", "Speak with Wren, by the Beacon", S_HAND, BT_TALK, N_WREN, 0, 13, Z_TOWN, 0, 0, MO_STILL, 0, 200, 800},
    {"Out Loud", "Tell the lampless who they are", S_NAMES, BT_KILL, M_LAMPLESS, 5, 14, Z_FELL, 88, 58, MO_BRIGHT, 0, 400, 1800},
    {"The Creditor", "Defeat the Creditor, with friends", S_SCALES, BT_KILL, M_CREDITOR, 1, 15, Z_FELL, 98, 20, MO_DEEP, 0, 800, 3000},
    {"Eleven Cups", "Return to Aldith, by the second light", S_HOME, BT_TALK, N_ALDITH, 0, 15, Z_FELL, 0, 0, MO_BRIGHT, I_CARRIED, 1200, 4000},
};
#define CHAPTER_TWO 13                                   /* the beat it starts with */
#define NBEATS ((int)(sizeof STORY / sizeof *STORY))
#define STORY_ASKED 11                                   /* the beat with an answer that is kept */
/* where the next scene is, in pixels */
static inline void beat_spot(const Beat *b, float *x, float *y) { if (b->how == BT_TALK) { *x = NPCS[b->what].x * TILE + 8; *y = NPCS[b->what].y * TILE + 12; } else { *x = b->x * TILE + 8; *y = b->y * TILE + 13; } }
#endif
