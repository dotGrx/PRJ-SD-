# PRJ SD!

PRJ SD! recreates *WWF SmackDown! 2: Know Your Role* (PlayStation, 2000) in Unreal Engine 5. The grappling, reversals, computer opponents, match rules and season are rebuilt in C++ from studying how the original works, and compared with it move by move and frame by frame. What you see and hear around it is modern: real lights and shadows, Niagara effects, smooth motion and today's resolutions.

PRJ SD! was made by the team at **[dot.DISCOVERY](https://discovery.onl/)**.

> **The game content is a separate download.** This repository holds the code only, and the game can't be played without the content files. See [Required content files](#required-content-files).

## What's in it

**The roster.** 66 wrestlers to choose from, with their moves, entrances, music and films, and two more that were cut from the original but are still on its disc.

**Match types**

- Single, Tag, Tornado Tag, Handicap, Triple Threat, Fatal 4 Way and Battle Royal
- Royal Rumble and King of the Ring
- Hell in a Cell, Cage, Ladder, Table, TLC and Casket
- Hardcore and Anywhere Fall, through the backstage areas
- I Quit, Iron Man, Special Referee and Slobber Knocker

**Everything around the matches**

- The whole season, with its stories, scenes, titles and rankings
- Create a P.P.V., Create a Stable and Create a Manager
- Rankings and Belt Records
- SmackDown, RAW and pay-per-view arenas, with 16 backstage areas
- Up to four players

**What is different from the original, on purpose**

- Mistakes of the original are fixed.
- Everybody and everything is unlocked from the start.
- The game saves by itself, with save slots instead of memory cards.
- Disqualifications are an option.
- The options have a page for resolution, display mode, frame limit and picture quality.

Create a Superstar and Create a Taunt are not in the game.

## Required content files

**Download: [PRJ SD! content (MEGA)](https://mega.nz/file/I01RDb5Y#qaG8xWMyUzeEuhLa58Ncq34KnE8iV7nlBiauZc0yJKY)**

The archive holds the project's `Content` folder: the maps, characters, motions, move and wrestler data, menus, sounds, music, films and materials. The code loads all of these when the game starts, so they are required both to play the game and to work on it in the editor. Without them the code still compiles, but there is no menu to open, no arena to load and no wrestler to pick.

They are not in the repository because of their size: about 1.5 GB and 14,000 files once extracted.

**To install them,** extract the archive into the folder that contains `PRJSD.uproject`, so that it looks like this:

```
PRJ-SD-/
├── Config/
├── Content/        <- from the download
│   ├── Movies/
│   ├── SD2/
│   └── ...
├── Source/
└── PRJSD.uproject
```

If you end up with `Content/Content`, move the inner folder up one level.

## Getting started

**You need**

- Windows 10 or 11, 64-bit, and a graphics card that supports DirectX 12
- Unreal Engine 5.8
- Visual Studio 2022 or later, with the **Desktop development with C++** and **Game development with C++** workloads
- About 15 GB of free disk space for the project, on top of Unreal and Visual Studio

**Steps**

1. Clone the repository:

   ```
   git clone https://github.com/dotGrx/PRJ-SD-.git
   ```

2. Download the [content files](#required-content-files) and extract them into the cloned folder.
3. Open `PRJSD.uproject`. When Unreal says modules are missing and offers to rebuild them, choose **Yes**. The first build takes several minutes, and the first launch also has to compile shaders.
4. The match level, `SD2_Match`, opens by default: press **Play** and you are in a match. To start from the menus, open `Content/SD2/Maps/SD2_FrontEnd` first.

If the rebuild fails, right-click `PRJSD.uproject`, choose **Generate Visual Studio project files**, open the solution and build **Development Editor**. Visual Studio shows the actual error.

## Controls

| Original button | What it does in a match | Keyboard | Controller |
|---|---|---|---|
| D-pad | Move | W A S D or the arrow keys | D-pad or left stick |
| Cross | Strike | J | Bottom button |
| Circle | Grapple | K | Right button |
| Square | Block; tap it with a direction to reverse | L | Left button |
| Triangle | Run, and stop running | Space or Left Shift | Top button |
| L1 | Special move, when you have one | I | Left bumper |
| R1 | Pick something up; with a direction: leave or enter the ring, climb | O | Right bumper |
| L2 | Taunt | U | Left trigger |
| R2 | Switch to another opponent | P | Right trigger |
| Start | Pause | Enter | Menu |

In the menus, Cross confirms and Triangle goes back.

## What's in the repository

| Folder | Contents |
|---|---|
| `Source/PRJSD` | The game code, one folder per system under `SD2` |
| `Source/SD2Editor` | Editor tools that fill the data assets |
| `Config` | Project settings |

Comments and test messages mention `RE`, `files` and `Scripts` folders. Those hold the research notes, the recordings of the original game and the import scripts. They are not part of this repository, and you don't need them to build or play.

## Build your own game with AI

**You don't need to be an experienced programmer to make something with this project.** With the help of an AI coding assistant, people who are new to code can build their own games from PRJ SD! You describe what you want in plain language, and the assistant finds the right code, changes it and explains what it did.

**Why an assistant can follow it**

The project is laid out so that an AI assistant can find its way around, change the right thing and tell you what happened:

- **One folder per system.** `AI`, `Arena`, `Entrance`, `Match`, `Season`, `Story`, `Wrestler` and the rest of `Source/PRJSD/SD2` each hold one part of the game. Match types such as Ladder and Royal Rumble have their own folders under `Match/Types`. The assistant can go straight to the part you're asking about.
- **The game is data, not code.** Wrestlers, moves, match types, arenas, menus and the season's stories are assets you edit in Unreal. A new wrestler, move, match type or arena needs no programming.
- **Plain names.** The settings you see in Unreal use everyday English, and what you read on screen is also what the assistant finds in the code.
- **The computer opponents are open to look at.** What they decide is in Behavior Trees, and how likely they are to do it is in tables.
- **One place to start.** **Project Settings > SmackDown 2** names one asset, `DA_SD2_Game`, and everything else hangs on it.
- **Notes point back to the original.** Comments often name the original game's routine the code follows, so the assistant can tell deliberate behaviour from a mistake.

**Getting set up**

1. Follow [Getting started](#getting-started) until the game runs.
2. Make a copy of your whole project folder, including `Content`. Git doesn't track `Content`, so it can't undo changes there.
3. Install an AI coding assistant that can read and change files on your PC, and open it in your project folder.
4. Give it the briefing below, then tell it what you want to make.

**The briefing**

Paste this in as your first message, or save it in the project folder as the instructions file your assistant reads every time:

```
This is PRJ SD!, an Unreal Engine 5.8 C++ project that recreates WWF SmackDown! 2.
I'm not an experienced programmer. Explain things in plain language, tell me what you are about to change before you change it, and give me exact steps for anything I have to do myself in Unreal.

- Game code is in Source/PRJSD/SD2, editor tools are in Source/SD2Editor. Classes start with SD2.
- Characters, moves, match types, arenas and menus are data assets in Content/SD2, a separate download that is not in git. Make sure I have a backup before changing any.
- Keep game data in assets, not in C++: no wrestler, move, match type, arena or /Game path belongs in code. DA_SD2_Game leads to all of them.
- A move works for every wrestler. Fix the move, never one wrestler.
- The match runs 30 times a second like the original, and what is drawn is smoothed in between. Random numbers are drawn in the original's order, so don't add or leave out a draw.
- Particles are Niagara systems and shadows come from Unreal's lights.
- Comments mention RE, files and Scripts folders. They are not part of this repository.
- Source files mix Windows and Unix line endings. Keep each file's own.
- Close the Unreal editor before building. Afterwards, tell me how to test the change in a match.
```

**Things you can ask**

- "Show me where a wrestler's moves are set, and walk me through changing one in Unreal."
- "How does the game decide when a wrestler kicks out of a pin?"
- "Make a new match type: a ladder match for four people."
- "The project won't build. Here is the error."

**Tips**

- Ask for one thing at a time, and test it in a match before moving on.
- If something looks wrong, describe what you saw: who was wrestling, which move, and what happened. The log in `Saved/Logs/PRJSD.log` helps too.
- If you don't understand an answer, say so and ask for it more simply.

## Credit

This project was achieved by the team at **[dot.DISCOVERY](https://discovery.onl/)**. You're welcome to build your own non-commercial game from it under the licence below, and all we ask is that you credit us. For example:

> Built with PRJ SD! by dot.DISCOVERY (https://discovery.onl/)

## Licence and Disclaimer

This project is a community-driven, non-commercial recreation of the original game using a modern engine.

The project is provided free of charge for personal enjoyment, preservation, education and community development.

Commercial use, resale, paid redistribution and commercial exploitation of the project's source code are prohibited.

Original source code created for this project is licensed under the **[PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0/)**.

All third-party intellectual property remains the property of its respective copyright holders. This project is unofficial and is not affiliated with or endorsed by the original developers or publishers.
