
## Coordinates

- IMPORTANT: Angles for behavior properties (so also in set and get behavior property responses) are in degrees.
- IMPORTANT: Positive Y is downward
- IMPORTANT: The default camera view extends from -5 to 5 on the X axis and -7 to 7 on the Y axis
- IMPORTANT: Note that Speed Limit maximumSpeed will also often have to be changed when changing the movement speed of actors.
- IMPORTANT: Gravity strength is scaled by 10 -- i.e., 1 unit of gravity strength is 10 units per second squared
- IMPORTANT: Properties for blueprints must be constants -- they cannot be expressions. Expressions can only be in rules. To set a property on an actor's creation, do this in the create trigger with set behavior property responses.  To continuously update a property based on an expression, do it in the create trigger nested in an infinite repeat.


## Style

- IMPORTANT: Try to separate logic into many smaller rules instead of a few big ones, this will let you edit them more granularly
- IMPORTANT: Write a 1-3 sentence note at the beginning of each rule describing it
- IMPORTANT: Write notes in rules to describe the logic, every few responses

## Actor lifetime and rules

- Responses can still run on an actor in a destroy trigger or after a destroy response -- they can even have waits and then the later responses will run after some time too -- they can also refer to Layout coordinates and will use the latest coordinates of the actor before destruction -- but referencing any other properties will give a zero value

## Castle Core Concepts

### Fundamental Building Blocks

**Actors**: Objects in your game (player, enemies, coins, walls, etc.)
- Each actor is created from a blueprint
- Actors have position and can move around
- Multiple actors can use the same blueprint

**Blueprints**: Templates that define what actors can do
- Like a recipe for creating actors
- Contains behaviors, artwork, and rules
- Changes to a blueprint affect all actors using it

**Behaviors**: Components that give actors abilities
- Each behavior adds specific functionality
- Actors can have multiple behaviors
- Behaviors have properties you can adjust

**Rules**: Visual scripts that define game logic
- Trigger: When something happens
- Response: What the actor should do
- Can chain multiple responses together

**Tags**: Labels to identify and group actors
- Useful for collision detection
- Can check if actors have specific tags
- Actors can have multiple tags

## Behaviors Reference

### Body Behavior (Layout)
**Purpose**: Gives actors physical presence and position in the scene.
**Required for**: All visible actors

**Properties**:
- x (X Position): Horizontal position in the scene
- y (Y Position): Vertical position in the scene
- angle (Rotation): Rotation in degrees
- width: Width of the actor (0.25 to 40)
- height: Height of the actor (0.25 to 40) 
- widthScale (Width Scale): Scale factor for width (-40 to 40)
- heightScale (Height Scale): Scale factor for height (-40 to 40)
- visible: Whether the actor is visible
- relativeToCamera: If true, actor stays fixed on screen (good for UI/HUD)
- paddingTop/Right/Bottom/Left: Padding values (-10 to 10)

**Triggers available with Body**:
- "When this collides with [tag]": Fires when colliding with actors with specified tag
- "When this is tapped": Single tap detection
- "While this is pressed": Continuous press detection
- "When a touch begins on this": Touch down event
- "When a touch ends on this": Touch up event
- "When this enters the camera viewport": Actor becomes visible on screen
- "When this exits the camera viewport": Actor leaves visible screen area

**Responses available with Body**:
- "If this is colliding with [tag]": Check if currently colliding
- "Face direction of motion": Rotate to face movement direction (with lerp 0-1)
- "If this is in the camera viewport": Check if currently visible

### Motion Behavior
**Purpose**: Controls how actors move through the scene. Has two types:
- **Dynamic Motion**: Affected by physics, gravity, forces
- **Fixed Motion**: Moves at constant rate, not affected by physics

**Dynamic Motion Properties**:
- vx (Velocity X): Horizontal velocity
- vy (Velocity Y): Vertical velocity  
- angularVelocity (Rotation speed): Rotation in degrees per second
- density: Mass density for physics (min 0.1)

**Fixed Motion Properties**:
- vx (X velocity): Constant horizontal speed
- vy (Y velocity): Constant vertical speed
- rotationsPerSecond: Rotations per second (displayed as degrees in UI)

**Motion Type Selection**:
- None: Actor doesn't move
- Fixed: Moves at constant rate
- Dynamic: Moved by forces and physics

### Drawing Behavior
**Purpose**: Provides visual appearance through artwork and animations.

**Properties**:
- initialFrame: Starting frame number (default 1)
- currentFrame: Currently displayed frame
- framesPerSecond: Animation speed (-30 to 30, default 4)
- playMode: Animation mode
  - "still": Static image
  - "play once": Play animation once and stop
  - "loop": Continuously loop animation
- loopStartFrame: Frame to start loop from (-1 for beginning)
- loopEndFrame: Frame to end loop at (-1 for last frame)
- opacity: Transparency (0 to 1)

### Tags Behavior
**Purpose**: Labels actors for identification and grouping. Essential for collision detection and targeting.

**Properties**:
- tagsString: Space-separated list of tags (e.g., "player enemy boss")

**Usage**:
- Tags are case-insensitive
- Multiple tags can be assigned to one actor
- Used in rules for "collides with tag" triggers
- Used for finding and counting actors

### Text Behavior
**Purpose**: Display text content on actors.

**Properties**:
- content: The text to display
- visible: Whether text is shown
- fontName: Font choice (DMSans, CourierPrime, Glacier, HelicoCentrica, Piazzolla, YatraOne, Bore, Synco, Tektur)
- fontSize: Base font size (default 10)
- fontSizeScale: Scale multiplier for font size
- emsPerLine: Number of 'm' characters that fit per line
- alignment: Text alignment (left, right, center, justify)
- color: Text foreground color (RGB values)
- backgroundColor: Text background color (RGB values)
- opacity: Text transparency (0 to 1)
- verticalAlignment: Vertical position (top, bottom, middle)

Both `color` and `backgroundColor` are also readable and writable from Lua scripts as `{ r, g, b }` tables in 0–1 — see [my.text.color](#text.color) / [my.text.backgroundColor](#text.backgroundColor) in the scripting reference.

### Styles Behavior
**Purpose**: Hold shared visual styling that other behaviors (e.g. Text rendering) read from. Useful when you want a consistent background/border/shadow look across multiple actors without duplicating every property.

**Properties**:
- backgroundColorEnabled: Whether the background fill is on
- backgroundColor: Background fill color (RGB values)
- borderEnabled: Whether the border is on
- borderColor: Border color (RGB values)
- borderRadius: Corner roundness (0–10)
- borderWidth: Border thickness (0–1)
- shadowEnabled: Whether the drop shadow is on
- dropShadowColor: Drop shadow color (RGB values)
- dropShadowOffsetX / dropShadowOffsetY: Drop shadow offset (-5 to 5)
- dropShadowOpacity: Drop shadow opacity (0–1)
- dropShadowRotatesWithActor: Whether the shadow rotates with the actor

The three color properties are also exposed to Lua scripts as `{ r, g, b }` tables — see [my.styles.backgroundColor](#styles.backgroundColor), [my.styles.borderColor](#styles.borderColor), [my.styles.dropShadowColor](#styles.dropShadowColor).

### Counter Behavior
**Purpose**: Store and track numeric values on actors.

**Properties**:
- value: Current counter value
- minValue: Minimum allowed value (default 0)
- maxValue: Maximum allowed value (default 100)

**Usage**:
- Perfect for scores, health, ammo, etc.
- Can be modified through rules
- Values are clamped to min/max range

### Solid Behavior
**Purpose**: Makes actors participate in physics collisions.

**Properties**: None (it's a flag behavior)

**Usage**:
- Without Solid, actors pass through each other
- Add Solid to make walls, platforms, obstacles
- Works with Body behavior for collision detection

### Input Control Behaviors

**Drag Behavior**
**Purpose**: Let players drag actors with touch.

**Properties**: None (it's automatic when enabled)

**Triggers**:
- When drag starts: Dragging begins
- When drag stops: Dragging ends

**Analog Stick Behavior**
**Purpose**: On-screen joystick control for movement.

**Properties**:
- speed: Movement speed (-50 to 50, default 6)
- turnFriction: How quickly it changes direction (0 to 10, default 3)
- axes: Control directions ("x and y", "x", "y")

**Triggers**:
- When analog stick begins: Control starts
- When analog stick ends: Control released

**Slingshot Behavior**
**Purpose**: Pull and release to launch actors. Useful for golf, archery, angry birds style games.

**Properties**:
- speed: Launch force (0 to 10, default 3.5)

**Triggers**:
- When sling gesture starts: Player begins dragging to aim
- When this is slung: Actor launched

**Tilt Behavior**
**Purpose**: Control using device tilt/accelerometer.

**Properties**:
- acceleration: Tilt sensitivity (-10 to 10, default 0.1)
- axes: Tilt directions ("x and y", "x", "y")

### Physics Behaviors

**Gravity Behavior (Falling)**
**Purpose**: Apply gravity to actors.

**Properties**:
- strength: Gravity force (default 1)

**Bounce Behavior**
**Purpose**: Make actors bouncy when they collide.

**Properties**:
- rebound: Bounciness (0 to 2, default 0.8)
  - 0 = no bounce
  - 1 = perfect bounce
  - >1 = gains energy on bounce

**Slow Down Behavior**
**Purpose**: Apply friction/damping to movement.

**Properties**:
- translation: Movement friction (min 0, default 5)
- rotation: Rotational friction (min 0, default 0.5)

**Axis Lock Behavior (Sliding)**
**Purpose**: Constrain movement to specific axes.

**Properties**:
- direction: Allowed movement ("horizontal", "vertical", "both", "none")
- rotates: Whether actor can rotate (default true)

### Audio Behaviors

**Music Behavior**
**Purpose**: Play background music and songs.

**Properties**:
- song: The song to play
- autoplay: When to start ("none", "once", "loop")

**Responses**:
- Play song: Start music
- Stop song: Stop music
- Play note: Play musical note

**Triggers**:
- When track plays note: Music event trigger

### Advanced Behaviors

**Camera Behavior**
**Purpose**: Control camera zoom and rotation when following this actor.

**Properties**:
- zoom: Camera zoom level (how close/far the view is)
- angle: Camera rotation angle

**Usage**:
- Use rule "Follow this with camera" to make camera track an actor
- Camera properties only apply when this actor is being followed

**Shared Behavior (Multiplayer)**
**Purpose**: Synchronize actors across multiple players.

**Properties**:
- uuid: Unique identifier for shared actor
- playerOwned: Whether controlled by individual players

**Triggers**:
- When this shared actor is loaded: Actor appears for a player
- When this shared actor is unloaded: Actor leaves for a player

**Responses**:
- Set shared ownership: Control who owns the actor
- If shared actor created by player: Check who created it

**Local Variables Behavior**
**Purpose**: Store per-actor variables (unlike global deck variables). Each actor instance gets its own values.

**Creating**: Add to blueprint components YAML — LocalVariables: localVariables: [{name, value}]
**In rules**: Use variableName with variableScope: "actor" to reference actor variables.
**Reset**: When actor is destroyed. Use for per-instance state like health, ammo, cooldowns.

**Portal Behavior (Link)**
**Purpose**: Create portals to other Castle decks.

**Properties**:
- targetDeckId: The deck to link to

**Usage**:
- Tap to navigate to another deck
- Shows preview of target deck
- Good for creating deck sequences or menus

**Avatar (drawing layer)**
**Purpose**: Render a user's profile photo as a circular texture on an actor. Avatars are implemented as a kind of Drawing2 layer (alongside vector and bitmap layers) — the "Avatar" blank blueprint from the Belt is a Drawing2 drawing that ships with an avatar layer at origin. At most one avatar layer per drawing.

**There is no separate Avatar behavior.** "Make this actor an avatar" means giving its Drawing2 component a layer with `isAvatar: true`. The previous `Avatar` behavior has been removed; do not try to add it.

**Creating avatar actors**:
- The intended creation path is the **"Avatar" blank blueprint from the Belt**. Start there for any actor that should depict a user's photo, then customize its other components (Body, Tags, Shared, etc.) like any other blueprint.
- To layer art on top of (or below) the photo, open the drawing and add additional Shapes or Paint layers. Layers above the avatar layer render on top of the photo; layers below render underneath. This is how you build things like "hat on top of avatar on top of body."
- A drawing can have at most one avatar layer. Adding a second `isAvatar: true` layer is rejected by the engine.
- You generally should not synthesize a Drawing2 `drawData` JSON with an `isAvatar` layer from scratch — start from the Avatar blueprint, which already has the right layer + frame shape and seeds the placeholder image.

**Shape**:
- On the layer: `isAvatar: true` (mutually exclusive with `isBitmap`).
- Per frame: `avatarX`, `avatarY`, `avatarRadius` — so position and size can animate across frames alongside any paint layers.

**Shared persistence flag**:
- `persistAfterDisconnect` is a Shared-component prop (default false). The editor currently shows the checkbox only for actors with an avatar drawing layer. When true, the actor sticks around after its owning player leaves and is reclaimed with its previous position/state if the same user reconnects. The underlying reclaim mechanism works generically for any persist-flagged shared actor.

**Sizing**:
- The avatar renders at the per-frame `avatarRadius` in drawData coordinates, then scales with the Body's widthScale/heightScale like any other drawing content. Non-uniform scales stretch the avatar to an ellipse.

**Rendering**:
- The avatar photo is circle-clipped and drawn at (`avatarX`, `avatarY`) with radius `avatarRadius`.
- A photo frame (if configured for the user) is drawn at 1.5x the avatar radius.
- Paint / vector layers above the avatar layer render on top; layers below render underneath.
- In the editor, avatars show a default owl silhouette placeholder rather than the creator's real photo.

**Depicted user vs. owning user**:
- The "depicted" user (whose photo is shown) is independent from the actor's Shared owner (the player whose device controls the actor). By default the depicted user is the owning user, but scripts can override this — for example, to show another player's avatar on an actor you own, or to show the user at a specific leaderboard rank.

**Lua API** — module-level under `castle.avatar`. Each method takes the actor as the first argument, and warn-and-no-op if the actor's Drawing2 doesn't have an avatar layer:
- `castle.avatar.setToCurrentUser(actor)` — depict the local player.
- `castle.avatar.setToUser(actor, userId)` — depict a specific user in the current session.
- `castle.avatar.setToOwner(actor)` — depict the shared owner of the actor.
- `castle.avatar.setToLeaderboardEntry(actor, config, index)` — depict the user at a given rank in a cached leaderboard (requires `castle.fetchLeaderboardData` to have been called first).
- `castle.avatar.getUser(actor)` — returns `{ username, userId, isActive }` for the depicted user, or nil.

**Usage**:
- For player tokens in multiplayer games: create a Shared, player-controlled avatar blueprint. It automatically depicts the owning player's photo. Optionally set `persistAfterDisconnect` so the token sticks around when the player briefly disconnects.
- For leaderboard displays: create non-shared avatar actors and script them with `setToLeaderboardEntry` after fetching leaderboard data, to show the top N players' avatars.

**Script Behavior**
**Purpose**: Advanced logic using Lua programming.

**Properties**:
- Lua script code (edited in Script tab)

**Triggers**:
- When receives script message: Custom script events

**Usage**:
- For complex logic beyond visual rules
- Can access and modify all behaviors
- Supports custom calculations and algorithms

## Rules System

### Overview
Rules define game logic using a trigger-response pattern. Each rule has:
1. **Trigger**: An event that starts the rule
2. **Response**: Actions to perform when triggered
3. **Expressions**: Values and calculations used in responses

### All Available Triggers

**Lifecycle Triggers**:
- When this is created: Actor enters the scene
- When this is destroyed: Actor is being removed
- When this shared actor is loaded: Multiplayer actor loads
- When this shared actor is unloaded: Multiplayer actor unloads

**Collision & Touch Triggers** (Body behavior):
- When this collides with [tag]: Collision with specific tag
- When this is tapped: Single tap on actor
- While this is pressed: Continuous press on actor
- When a touch begins on this: Touch down event
- When a touch ends on this: Touch up event
- When this enters the camera viewport: Becomes visible
- When this exits the camera viewport: Leaves screen

**Movement Triggers** (Dynamic Motion):
- When velocity changes: Speed or direction changes
- When this stops moving: Actor comes to rest

**Animation Triggers** (Drawing behavior):
- When animation ends: Animation completes
- When animation loops: Animation restarts
- When animation frame changes: Any frame change
- When animation reaches frame [N]: Specific frame reached

**Input Triggers**:
- When drag starts (Drag behavior)
- When drag stops (Drag behavior)
- When sling releases (Sling behavior)
- When analog stick begins (AnalogStick behavior)
- When analog stick ends (AnalogStick behavior)
- When text is tapped (Text behavior)

**Value Change Triggers**:
- When counter changes (Counter behavior)
- When counter reaches value [N] (Counter behavior)
- When variable changes (Variables)
- When variable reaches value [N] (Variables)
- When ticker changes (Ticker)

**Tag Triggers**:
- When gains tag [tag] (Tags behavior)
- When loses tag [tag] (Tags behavior)

**Music Triggers**:
- When track plays note (Music behavior)
- When clock reaches beat (Clock)
- When clock reaches bar (Clock)

**Script Triggers**:
- When receives script message (Script behavior)

### All Available Responses

**Actor Management**:
- Create actor from [blueprint]: Spawn new actor
- Create text [content]: Create text box
- Destroy this actor: Remove from scene
- Hide all text boxes: Hide text displays

**Movement Responses**:
- Move toward own angle: Move forward
- Move toward [actor]: Follow target
- Face direction of motion: Auto-rotate

**Behavior Control**:
- Enable [behavior]: Turn on behavior
- Disable [behavior]: Turn off behavior
- Modify property [property] of [behavior]: Change value

**Scene Navigation**:
- Send player to card [card]: Go to different card
- Send player to last update card: Go to update
- Restart this card: Reset scene

**Control Flow**:
- If [condition]: Conditional execution
- Repeat [N] times: Loop N times
- Repeat every [N] seconds: Infinite loop with delay
- Stop repeating: Break out of loop
- Wait [N] seconds: Pause execution

**Acting on Other Actors**:
- Act on [actors with tag]: Run responses on tagged actors
- Act on closest [tag]: Target nearest actor
- Act on other: Target collision partner

**Variables & Counters**:
- Set variable [name] to [value]: Store value
- Reset variable [name]: Clear value
- Reset all variables: Clear all
- Set counter to [value]: Update counter
- Modify ticker: Update ticker value
- Reset ticker: Clear ticker

**Sound & Music**:
- Play sound [sound]: Play sound effect
- Stop all sounds: Stop audio
- Play song [song]: Start music
- Stop song: Stop music
- Play note [note]: Play musical note

**Camera**:
- Follow this with camera: Camera tracking
- Move to front: Bring to foreground
- Move to back: Send to background

**Multiplayer**:
- Set shared ownership: Control multiplayer actor

**Special**:
- Save to leaderboard: Store high score
- Show leaderboard: Display scores
- Offer snapshot: Save game state
- Set clock tempo: Change music timing
- Share text: Offer to share a text `message` (e.g. an emoji result grid). The player can share to other apps, to a party, as a comment, or copy it. A link to play the deck is included automatically. The `message` supports the same variable interpolation as text actors — write `$variableName` (or `$username` in multiplayer) inside the message and it will be substituted with the variable's value at the time the response runs. For dynamic text built from script (rather than rules), use `castle.shareText(text)` instead.

### Condition Responses (return true/false)

- If this exists: Check if actor is alive
- If this is colliding with [tag]: Current collision check
- If this is in camera viewport: Visibility check
- If counter meets condition: Value comparison
- If variable meets condition: Variable comparison
- If expression meets condition: Custom logic
- If coin flip: 50/50 random chance
- If in screen [type]: Check play context
- If mirror permissions enabled: Check permissions


---


## Behaviors

### Analog stick {#behaviors-analogstick}

# Analog stick

**Analog stick** is an interactive [Behavior](#behaviors-behavior) that causes the blueprint's actors to [move](#behaviors-motion) around the screen in response to a virtual analog stick.

Analog stick differs from [Drag](#behaviors-drag) because individual actors don't need to be touched; the player can touch anywhere on the screen to use the virtual analog stick, and can cause any number of actors to move at once.

Castle's default **Character** blueprint uses a combination of Analog stick and [Slow down](#behaviors-slowdown) to cause a little guy to walk around the screen.

## Properties

- **Speed**: Increasing speed causes the analog stick to drive the actors at a higher speed.
- **Turn friction**: Higher turn friction causes actors to turn corners more sharply, which can make certain types of games feel more responsive.
- **Axes**: Whether to apply the analog stick to the x axis (horizontal motion), y axis (vertical motion), or both.


---

### Behavior properties {#behaviors-behavior}

A **Behavior** is a component of a [Blueprint](#reference-blueprint) which specifies how the blueprint's actors should behave. Common examples of behaviors include different types of physical movement, such as responding to [Gravity](#behaviors-gravity), and interactive controls, such as [dragging](#behaviors-drag).

The most common way to add behaviors to blueprints is to open the [Inspector](#reference-inspector), navigate to the **Movement** tab, and press **Add physics or controls**.

Another example of a behavior is [Music](#behaviors-music), which can be added from the **General** tab of the [Inspector](#reference-inspector).

## Behavior properties

Many behaviors have adjustable properties. For example, the [Gravity](#behaviors-gravity) behavior has a property **strength** which governs how strong the force of gravity should be when it causes that blueprint's actors to fall. After you've added a behavior to a blueprint, you can edit the behavior properties in the inspector.

## Changing a behavior with Rules

You can edit any behavior from the [Inspector](#reference-inspector) while you are creating a deck. However, it's often useful to change how certain actors behave in the middle of playing the deck. Most behaviors can be changed at play time using [Rules](#reference-rule):

* The **Modify a behavior property** [Response](#reference-response). For example, you could make gravity weaker when the player picks up an item.
* The responses for **enabling** and **disabling** a behavior. For example, you could disable slinging a golf ball while the ball is already in the air, then re-enable it when the ball stops moving.
* The [expression](#expressions-expression) for **The value of a behavior property** can be used to read the current value of any behavior property.


---

### Properties {#behaviors-bounce}

**Bounce** is a [behavior](#behaviors-behavior) that causes actors to bounce when [colliding](#reference-collision) with solid actors.

[Solid](#behaviors-solid) needs to be enabled for **Bounce** to work.

## Properties

* **Rebound**: The amount to bounce. A rebound of 1 means that the object will have the same speed before and after the collision, but in a different direction. Below 1 means the actor will lose some momentum during the bounce. Rebound higher than 1 means the actor will gain momentum, which is not realistic but can be interesting!


---

### Using Drag with [Rules](#reference-rule) {#behaviors-drag}

**Drag** is an interactive [behavior](#behaviors-behavior) which causes the blueprint's actors to be draggable when touched.

You can add Drag by opening the [Inspector](#reference-inspector) for a blueprint, navigating to the **Movement** tab, and pressing **Add physics or controls**. Make sure the blueprint already has [Dynamic motion](#behaviors-motion).

## Using Drag with [Rules](#reference-rule)

* Drag adds [Triggers](#reference-trigger) for **When a drag starts on this** and **When a drag stops on this**.
* Drag can be enabled or disabled during play time using the **Enable/Disable behavior** [Responses](#reference-response).


---

### Using Slingshot with [Rules](#reference-rule) {#behaviors-slingshot}

**Slingshot** is an interactive [behavior](#behaviors-behavior) which causes the blueprint's actors to move when the user drags anywhere on the screen and releases. Slingshot is useful for games like golf, archery, angry birds, or anything where you want to accumulate tension in some direction and release it.

You can add Slingshot by opening the [Inspector](#reference-inspector) for a blueprint, navigating to the **Movement** tab, and pressing **Add physics or controls**. Make sure the blueprint already has [Dynamic motion](#behaviors-motion).

## Properties

* **Speed**: How fast the actors should move in proportion to the player's sling gesture.

## Using Slingshot with [Rules](#reference-rule)

* Slingshot adds [Triggers](#reference-trigger) for **When the sling gesture starts** and **When this is slung**.
* Slingshot can be enabled or disabled during play time using the **Enable/Disable behavior** [Responses](#reference-response).


---

### Properties {#behaviors-gravity}

Gravity is a [behavior](#behaviors-behavior) which causes a blueprint's actors to fall. Specifically, it increases the downward velocity of an actor over time.

You can add Gravity by opening the [Inspector](#reference-inspector) for a blueprint, navigating to the **Movement** tab, and pressing **Add physics or controls**. Make sure the blueprint already has [Dynamic motion](#behaviors-motion).

## Properties

* **Strength**: How much to apply the force of gravity downward. It's scaled by 10 so 1 unit of strength is 10 units per second squared.

## Using Gravity with [Rules](#reference-rule)

* Gravity can be enabled or disabled using the **Enable/Disable behavior** [Response](#reference-response).


---

### Layout {#behaviors-layout}

**Layout** is a [behavior](#behaviors-behavior) that causes an actor to have a physical body with an x and y coordinate, rotation, and scale in card space.

All Castle blueprints automatically have the layout behavior. Having a body is required to add [motion and physics](#behaviors-motion), [detect collisions](#reference-collision), and respond to controls like [dragging](#behaviors-drag) or tapping.

You can set the position and layout properties of an actor either by placing it directly in the scene from the [Belt](#reference-belt), creating it with a [Rule](#reference-rule), or modifying its properties from [Rules](#reference-rule) or [Scripts](#scripts-intro).


---

### Using Motion {#behaviors-motion}

**Motion** is a [Behavior](#behaviors-behavior) that allows [Actors](#reference-actor) to move through [Card](#reference-card) space.

## Using Motion

To add motion to a [Blueprint](#reference-blueprint), open the [Inspector](#reference-inspector) for that blueprint, navigate to the **Movement** tab, and change the **Motion** control to either **Fixed** or **Dynamic**. If you aren't sure which one you need, it's usually better to pick **Dynamic**. See below for more details on the differences between fixed and dynamic motion.

## Fixed vs. Dynamic motion

Actors with **Fixed Motion** move at a constant rate; their velocity can never be changed by outside forces like [Collisions](#reference-collision). This can be useful if, for example, you want a windmill which always rotates the same way, or a cloud which drifts across the screen.

Actors with **Dynamic Motion** can change their velocity when they are acted on by external forces. This is usually what you want for any object where you expect it to have physics. In fact, dynamic motion is required to add interactive controls, such as [Drag](#behaviors-drag), and to change the way actors move through space, such as making them [slow down](#behaviors-slowdown).

In a [multiplayer](#multiplayer-introduction) deck, actors which are both Shared and have Dynamic motion are subject to constraints on their collisions. For more info, see [Shared blueprints#Collisions](#multiplayer-shared-blueprints).

Internally, Castle uses [Box2D](https://box2d.org/), where fixed motion corresponds to a kinematic body and dynamic motion corresponds to a dynamic body.

## Properties

- X Velocity
- Y Velocity
- Rotational Velocity
- Density (Dynamic only), which affects the object's mass


---

### Core concepts {#behaviors-music}

**Music** is a [Behavior](#behaviors-behavior) that causes actors to play music during the gameplay of a [Card](#reference-card). Music in Castle consists of samples, tones, microphone recordings, and other effects that are triggered in a sequence and pitched up and down to form melodies and rhythms.

## Core concepts

* All music in Castle is synchronized with the [Clock](#reference-clock). The clock measures beats, bars, and steps, which provide the template for the musical structure and rhythm.
* Every [Blueprint](#reference-blueprint) can have at most one **Song**.
* A song consists of one or more **Tracks** and a bank of **Patterns**.
* Each track has an **Instrument** (such as a drum synthesizer, a piano sample, or a recording from the device microphone, or something else) and a sequence of **Patterns**. You can name each Track whatever you want.
* A **Pattern** is a representation of some musical notes over time, such as a melody, or a drum beat, or a bassline.

## Adding and Editing Music

To add Music to a blueprint, open the [Inspector](#reference-inspector) for that blueprint, navigate to the **General** tab, and scroll down to **Music**. Tap the **[+]** to add music (if there isn't any yet), then tap the music to open the music editor.

By default, actors will automatically play their music at the next bar after the actor is created. Therefore, if you want to play music in your card, just make sure at least one actor with music is present in the card.

## Adding tracks

From the music editor, press the **[+] ADD** button on the left edge of the song view. You'll have options to add drums, samplers, generated sound effects, recordings, or sound files from your device. There are also some preset beats and melodies you can choose to help get started.

## Adding patterns and opening the pattern editor

In the song view, patterns are shown as colored squares. Tap a Pattern to select it, or tap in the empty space next to a Track to create a new Pattern in that space. To edit the selected pattern, either press "Edit" at the bottom of the screen, or tap the same Pattern again. This will move from the song view to the pattern view.

## Editing patterns to make melodies and beats

From the pattern view, you'll see a grid with beats, bars, and steps. It sort of resembles the [Art](#reference-art) tool but for musical notes. Touch the grid to add notes, or use the eraser tool to remove notes.

## Previewing your music

From the music editor, press the button that looks like a music note with a play symbol to preview the music you're working on. If you're viewing a pattern, the editor will loop just that one pattern; if you're viewing the whole song, the editor will play the whole song.


---

### Slow down {#behaviors-slowdown}

# Slow down

**Slow down** is a [behavior](#behaviors-behavior) that causes actors with [dynamic motion](#behaviors-motion) to passively slow down.

Slow down has two properties, one to slow down its translation in x/y space, and one to slow down its rotation. The higher the value, the faster the actor will slow down.

Slow down depends on the mass of the actor, which is determined by the area of its [collision shapes](#reference-collision) and its [density](#behaviors-motion). An actor with larger collision shapes will have more inertia (tend to keep moving) compared to a smaller actor.

A common pattern is to combine slow down with [Analog stick](#behaviors-analogstick). When the player stops engaging the analog stick, enable slowdown; when the user starts engaging the analog stick, disable slowdown.


---

### Solid and multiplayer {#behaviors-solid}

**Solid** is a [behavior](#behaviors-behavior) that that determines whether the actor can overlap with other actors during a [collision](#reference-collision).

Solid actors can behave differently depending on what kind of [Motion](#behaviors-motion) they have.

* Solid actors with no motion (for example, walls) will never change position after a collision.
* Actors with fixed motion will avoid changing their velocity after a collision.
* Actors with dynamic motion may change both their position and their velocity after a collision. They are pushed away by other solid actors.

For more information, see [Collision](#reference-collision) and [Motion](#behaviors-motion).

## Solid and multiplayer

When building [multiplayer](#multiplayer-introduction) decks, there's a special case you need to be aware of. [Shared](#multiplayer-shared-blueprints), [Dynamic](#behaviors-motion) actors will not behave as Solid when colliding with other Shared, Dynamic actors. For more detail, see [Shared blueprints#Collisions](#multiplayer-shared-blueprints).


---

### Adding text {#behaviors-text}

**Text** is a [behavior](#behaviors-behavior) that causes [actors](#reference-actor) to display text. Actors displaying text are sometimes referred to as **Text Actors**.

All text actors have a **content** property indicating the text they'll display, such as "Welcome to my game". They also have a size, font, text alignment, and color. Text actors do not use [Art](#reference-art), but they have a physical [body](#behaviors-layout), allowing them to [move](#behaviors-motion) and [collide](#reference-collision).

## Adding text

To add text to a [card](#reference-card), go to the [Belt](#reference-belt) and press the **+** button to add a new [Blueprint](#reference-blueprint). In the sheet that appears, choose **Text.**

## Displaying the value of [variables](#reference-variable)

Inside any Text, you can write the variable name (including the $) to display the value of the variable when the deck is played. For example: "Your score is $score".

## Displaying the shared owner's username

In a [multiplayer](#multiplayer-introduction) deck, you can write '$username' to display the Castle username of the user that controls this actor. For an example, see [Player nametags](../multiplayer/examples/nametags).

## Prompting the player for some text

Use the scripting method [castle.getTextInput](#scripts-castle-library-reference) to prompt the player for a string (show the device keyboard).

## Text boxes

**Text boxes** are a special kind of text that can only be added during gameplay using the **Create a text box** [Response](#reference-response). They use one specific font, and they cannot collide or use physics. They can optionally run a [Rule](#reference-rule) when tapped. They can be useful to provide instructions, dialogue, alerts, buttons, or other interface text that doesn't need to be part of [card](#reference-card) space.

The **Create a text box** response takes `foregroundColor` and `backgroundColor` parameters (with palette swatch pickers in the rules inspector). When the deck author hasn't customized them, tappable text boxes (`action` set to "dismiss" or "perform response") auto-invert the defaults so they look tappable, while non-tappable text boxes use the default light-on-dark style.


---

### Properties {#behaviors-tilt}

**Tilt** is an interactive [behavior](#behaviors-behavior) which causes the blueprint's actors to move in response to tilting the device.

You can add Tilt by opening the [Inspector](#reference-inspector) for a blueprint, navigating to the **Movement** tab, and pressing **Add physics or controls**. Make sure the blueprint already has [Dynamic motion](#behaviors-motion).

Used by itself, the tilt behavior causes actors to accelerate without any limits, which means that if someone holds their device at an angle, the actor will keep moving faster and faster, like a ball rolling down a hill. In order to make the movement easier to control, it's a good idea to combine tilt with Slow Down or Speed Limit behaviors.

Sometimes this device sensor is referred to as **accelerometer**.

## Properties

* **Acceleration**: How much acceleration to apply to the actor from the device tilt.
* **Axis**: One of **x and y**, only **x,** or only **y**.

## Using Tilt with [Rules](#reference-rule)
* Tilt can be enabled or disabled using the **Enable/Disable behavior** [Response](#reference-response).
* There are individual [Expressions](#expressions-expression) for **Device Tilt X** and **Device Tilt Y** that can be used to control other things instead of acceleration.


---

## Expressions

### Using Expressions {#expressions-expression}

An **Expression** is a representation of a value that is resolved while the deck is playing. Some common uses for expressions include: Reading the value of variables, performing simple math, or creating randomness. Expressions can also be nested and combined to support more complex things, such as calculating health for characters, crafting procedural games and animations, and even making generative artwork.

Expressions always resolve to a numeric value.

Some expressions take arguments. For example, when reading the value of a [Variable](#reference-variable), you need to specify which variable to read. When adding two numbers, you need to specify which two numbers (or expressions) to add. Other expressions don't take any arguments, such as the **Time elapsed since the card started**.

## Using Expressions

Expressions are an important component of [Rules](#reference-rule) in Castle. Typically, when editing a rule, any numeric value can be an expression. To edit an expression, look for the round beaker icon to the left of a number input. Press it to open a sheet to edit that expression.

## List of Expression Types

Some expressions are contextual to the enclosing [Response](#reference-response). For example, the "Number of repeats finished" expression only appears if already inside a [Repeat](#reference-repeat) response.

### Values

* A constant number. This is the same as not using an expression.
* The value of a [variable](#reference-variable)
* The value of a [Behavior](#behaviors-behavior) property

### Choices

* Weighted choose
* Choose
* Maximum
* Minimum

### Randomness

* [A random number with a Gaussian distribution](#expressions-gaussian)
* [Perlin noise in 2 dimensions](#expressions-perlin)
* A random number in a range

### Spatial relationships

* The Y coordinate of the user's touch
* The X coordinate of the user's touch
* The speed of an actor
* The angle of motion of an actor
* The angle from one actor to another (degrees)
* The distance between two actors

### Arithmetic

* The number of [Repeats](#reference-repeat) finished
* Logarithm
* Power
* Modulo
* Divide
* Multiply
* Subtract
* Add

### [Clock](#reference-clock)

* Time elapsed since the card started
* The clock tempo
* Time since the last beat
* The current bar
* The current beat in the current bar
* Beats elapsed since the card started

### [Music](#behaviors-music)

* The note played (only appears under the "track plays note" trigger)

### Functions

* The number of actors with a [Tag](#reference-tag)
* [Smooth](#expressions-smooth)
* Degrees to radians
* Sine
* Clamp a value between two bounds
* Mix two values
* Round
* Round down
* Absolute value

### Sensors

* Device [Tilt](#behaviors-tilt) X
* Device Tilt Y


---

### Why it's useful in games {#expressions-gaussian}

---
title: A random number with a Gaussian distribution
---

A **random number with a Gaussian distribution** is an [Expression](#expressions-expression) for adding randomness near a center value.

This expression takes two values, a mean and a standard deviation, and returns a value close to the mean more often than values far away.

You might also know [gaussian distribution](https://en.m.wikipedia.org/wiki/Normal_distribution) by other names, such as **normal distribution** or **bell curve**.

## Why it's useful in games

The gaussian distribution is useful when you want to represent randomness as a "center" value (the average) with some jitter on either side, but bias mostly toward the center. There are lots of cases where something is best expressed as "About N, plus or minus M". Here are some examples:

* You want to launch an arrow approximately upwards, but the archer is a little bit inaccurate. One way of thinking of this is that the arrow's angle is about 90 degrees, but might be a few degrees crooked to the left or right. You could represent this as a gaussian expression with a mean of 90 and a standard deviation of 3. Usually the arrow will be accurate, but occasionally it won't.
* You have a camp fire which creates smoke, and you want the smoke to mostly appear centered on the fire, but a little bit to either side. You might use gaussian distributions for the relative X and Y position of the smoke: **Repeat every 0.5 seconds: Create actor Smoke at relative position: (Gauss(0, 1), Gauss(0, 1))**. The "center" is (0, 0), but the smoke will, over time, appear in a range around the center. But it will most often appear close to the center.

Unlike the **random number in a range** expression, which is always equally likely to choose any number in the entire range, Gaussian will be more likely to stay close to the center. Many naturally occurring physical processes and phenomena tend to follow a gaussian distribution, so some people prefer this expression just because it looks more realistic.

## Mean and Standard Deviation

**Mean** represents the central value of the normal distribution. A gaussian distribution with a mean of 1 will have 1 as the center of the curve.

**Standard Deviation** represents the interval of values from the mean moving outwards. A gaussian distribution with a standard distribution of 2 will multiply the intervals to 2 (values 0 to -2 and 0 to 2 will have a 34% chance, values -2 to -4 and 2 to 4 will have a 14% chance, etc.). A higher standard deviation (greater than 1) will flatten the bell curve, and the probabilities of the values around the mean will became more similar. A lower standard deviation (lower than 1) will squeeze the bell curve, and the probabilities of the values close to the mean will increase, and the values far from the mean will decrease. A standard deviation of 0 will return only the value of the mean. Standard Deviations cannot be negative.


---

### What do I use this for? {#expressions-perlin}

---
title: Perlin noise in 2 dimensions
---

*See [the Wikipedia page on Perlin noise](https://en.wikipedia.org/wiki/Perlin_noise) for more information.*

Perlin noise is an [Expression](#expressions-expression) that takes in two values, an X and Y position, and returns a single value between 0 and 1. The value returned by Perlin noise is a psuedo-random value and can form pleasingly random yet uniformly distributed patterns when viewed alongside neighboring values.

## What do I use this for?
This is useful when you want something to feel random, but to change smoothly through space. For example, you could generate random terrain by using the X and Y of the card space as inputs, and assigning the Perlin output to the height of the hills at that location.

[Here](https://s.castle.xyz/WfCb3q9Dhg) is an example of a deck that uses Perlin noise. To see how it works, [view the source](#reference-view_source) of the deck in Castle, then [inspect](#reference-inspector) the blue square actor.


---

### Smooth {#expressions-smooth}

---
title: Smooth
---

The **smooth** expression returns a value which is smoothed over time.

Given a number that changes over time, N(t), and a **smoothing** parameter, this expression updates its output Y each step with the following:
'''
Y(0) = N(0)

Y(t) = Y(t - 1) + dt * (N(t) - Y(t - 1)) / smoothing
'''


---

## Multiplayer

### Introduction to Multiplayer {#multiplayer-introduction}

---
sidebar_position: 1
---

# Introduction to Multiplayer

You can use Castle to create multiplayer games with real-time shared state.

This section of the docs assumes you are familiar with the fundamentals of creating with Castle, such as [Blueprints](#reference-blueprint), [Actors](#reference-actor), [Behaviors](#behaviors-behavior), [Rules](#reference-rule), and [Tags](#reference-tag).

Creating muliplayer games is more complicated than creating single-player games in a few ways:

- State needs to be synchronized across many devices.
- When modifying an actor, you need to be aware of which device controls the current actor.
- When running logic in general, you need to be aware of which device is the one running the logic.
- Groups of people will be grouped into Sessions, and different types of Session behave differently.

Castle provides a system for deciding who controls what. The system is described in [Shared blueprints](#multiplayer-shared-blueprints) and [Sessions](#multiplayer-sessions).

## Example multiplayer patterns

Many common patterns in Castle change when transitioning from single-player to multiplayer. To cover some common cases, check out our list of focused [Multiplayer examples](examples).


---

### Sessions {#multiplayer-sessions}

---
sidebar_position: 3
---
# Sessions

A session is a group of players who share the same state in a [multiplayer](#multiplayer-introduction) game. The [shared actors are synchronized](#multiplayer-shared-blueprints) between this group of players on the same deck. People can join different types of sessions, and the type of session affects how the deck runs.

## Public sessions

When someone plays a multiplayer deck from a public space like Home, Explore, or the web, by default they join a public session. Public sessions can contain anybody using Castle. When the public session has too many people, Castle automatically creates another public session and routes new users to the new session.

Public sessions are not persisted. When everybody leaves a public session, its state is permanently forgotten.

## Party sessions

When someone plays a multiplayer deck from a Party, they join a session which is private to only the people in that party.

When everybody leaves a party session, [Session-controlled actors](#multiplayer-shared-blueprints) in the session are persisted. For example, if a multiplayer game had a mechanism where players placed blocks in the scene, and the block actors were Session-controlled, then the arrangement of blocks would remain after all players depart, and would reload in the same state next time somebody joins the same session.

Players in the party can press a 'Start new session' button at any time, which creates a new Session and sends it to the containing party chat.

## Session-controlling device

In all sessions, exactly one device is the "session-controlling-device". This device runs on Castle's servers, and runs logic for the session-controlled actors for the session. Player-controlled actors are managed by the controlling player's device.

To debug logic running on other devices, either use the 'Print a log' rule response, or use the print() function in a lua script. In both cases, logs from all devices in the session are streamed to the creator's device when editing the game.


---

### Party {#reference-party}

A **Party** is a space on Castle for a small group to chat and play decks together.

## Integrating decks with parties

Some decks may be well-suited to playing in a small group; for example, multiplayer games, or single player games with leaderboards.

- You can check whether the deck is being played from a party using the 'If this deck is being played in a screen' rule condition, or with the castle.isInScreen() function.
- You can send a message to the current party using the 'Send a message to the party' rule response. For example, you could let the party know when someone has taken a turn.

## Parties and multiplayer

When someone plays a multiplayer deck from a Party, they join a session which is private to only the people in that party.

You can get a list of all the players in the current party with the castle.getUsersInParty() function.


---

### Shared blueprints {#multiplayer-shared-blueprints}

---
sidebar_position: 2
---
# Shared blueprints

Multiplayer decks in Castle synchronize some of the actors between devices. To synchronize an actor, use the settings under the Multiplayer section of the Logic tab.

When a blueprint is Shared, it can be either Player-controlled or Session-controlled. Non-shared blueprints are referred to as Local blueprints.

## Local blueprints

When a blueprint isn't shared, it's local. This is the default for ordinary, non-synchronized blueprints.

![hi](./assets/multiplayer-local.jpg)

Actors from these blueprints are not synchronized with other devices. For example, if you create a local actor from a rule, that actor only appears on the device on which the rule ran. If you place a local actor from the belt, each device gets a separate unsynchronized instance of the actor.

## Shared, player-controlled blueprints

Blueprints that have Shared and Player Controlled selected in the Multiplayer section of the Logic tab.

![hi](./assets/multiplayer-player-controlled.jpg)

- [Synchronized](#synchronization) to other devices in the session.
- Tend to be used for actors that directly represent or respond to inputs from one player — eg. avatars, actors a player is dragging, temporary text messages, …
- Destroyed when the controlling user leaves.
- Actors placed initially in the scene (by dragging from the belt) are created when a user joins, controlled by the user that joined.
- Actors created from a rule are controlled by the user whose device the rule ran on.
- On the controlling user's device, responds to controls from behaviors like Analog Stick, Drag and Slingshot; and touch triggers are fired.
- Rule triggers are fired on the controlling user’s device only.
    - Exception: "When this loads" and "When this unloads"
- Responses that modify the actor will only run if they are initiated from the controlling user's device.
    - Exception: responses that add tags run on all devices.

## Shared, session-controlled blueprints

Blueprints that have Shared and Session Controlled selected in the Multiplayer section of the Logic tab.

![hi](./assets/multiplayer-session-controlled.jpg)

- [Synchronized](#synchronization) to other devices in the session.
- Tend to be used for actors that are independent of any particular player — eg. npcs, moving platforms, crates, …
- Not destroyed when any user leaves, they stick around.
    - Can still be destroyed by rules.
- Actors placed initially in the scene (by dragging from the belt) are created when the session starts, controlled by the [session-controlling-device](#multiplayer-sessions).
- Actors created from a rule are controlled by the [session-controlling-device](#multiplayer-sessions), regardless of which device ran the rule.
- Does not respond to controls from behaviors like Analog Stick, Drag and Slingshot. Touch triggers are not fired.
- Rule triggers are fired on the session-controlling-device only.
    - Exception: "When this loads" and "When this unloads"
- Responses that modify the actor will only run if they are initiated from the session-controlling device.
    - Exception: responses that add tags run on all devices.
        - Example: This allows adding an '#open' tag to a door on collision with an avatar to run on the avatar’s owner’s device. The session-controlling-device could then actually open the door in the “On add tag #open” trigger.
- [Persisted between plays](#multiplayer-sessions) when the multiplayer deck was played from a Party.

## Synchronization

Actors from blueprints with Shared selected are synchronized to other devices in the session.

- All behavior properties, enable/disable, motion, tags, local variables are synchronized in real-time.
- Motion is still simulated locally on all devices to keep things looking smooth, but is overridden by motion updates received from the controlling device.

## Loading and unloading shared actors

'When this loads' and 'When this unloads' are special [triggers](#reference-trigger) which fire on all devices for shared actors.

Examples:
- A shared actor is created. 'When this is created' only fires on the owning device. 'When this is loaded' fires on both the owning device and on all the other synchronized devices.
- A shared actor is destroyed. 'When this is destroyed' only fires on the owning device. 'When this is unloaded' fires on both the owning device and on all the other synchronized devices.
- The player opens a shared session where session-owned actors were persisted from a previous play. "When this is created" does not fire, but "when this is loaded" does fire.
- A player exits the session by closing the app. No rules fire on the player's device (because the app is no longer running). On other devices, "when this is unloaded" runs on the synchronized actors that were controlled by that player.

In all of the above cases, the other restrictions still apply, e.g. responses that modify the actor will be ignored unless they are initiated from the owning device.

## Testing for ownership

Use the [condition](#reference-condition) 'If this shared actor is owned by the current device' to test whether the current rule is running on the device that owns the actor. Useful when combined with "When this is loaded" and "When this is unloaded".

For example, if an actor is Session-owned, this condition will be true on the Session-controlling device. If an actor is Player-owned, this condition will be true only on the device of the controlling player.

## Changing ownership

Use the response "Change who controls this actor" to switch control of a shared actor.

- From player-controlled to session-controlled: This can be useful to impart player-specific properties a newly created actor before handing it off to the session.
- From session-controlled to player-controlled: When called from a Tell where the telling actor is player-controlled, attemps to make the told actor player-controlled by the telling player.

## Collisions

Shared actors with [Dynamic motion](#behaviors-motion) and [Solid](#behaviors-solid) pass through each other, i.e., they behave as if Solid was turned off for [collisions](#reference-collision) with other Shared Dynamic actors. They still do not pass through Static or Fixed actors.

Collision triggers and the “If colliding” response operate as usual for all collisions.

## Usernames

'$username' in a text actor displays the controlling user’s username.


---

### Examples

#### Player nametags {#multiplayer-examples-1-nametags}

# Player nametags

In multiplayer games, you often want to know who else is playing the game with you.

In this example, we have a multiplayer game where every player controls a character. Each character also has a nametag&mdash; a piece of text that follows them around the game, displaying the username of the player controlling that character.

## Example deck

[Multiplayer example: Nametags](https://s.castle.xyz/v-lDX0-fMzy2)

## Structure

- The character is a Shared, Player-controlled blueprint.
- The nametag is a Shared, Player-controlled [Text](#behaviors-text) blueprint with the content '$username'.
- When created, the character also creates a nametag next to itself.
- The nametag continually sets its position to its creator's position.

## Notes

- Outside of Text actors, you can also access the owning player's Castle username with the script method [getSharedOwnerUsername()](#scripts-actor-reference).


---

#### Shared collectibles {#multiplayer-examples-2-shared-collectible}

# Shared collectibles

This example demonstrates a multiplayer game where each player controls a character, and there's a shared collectible gem which only one player can collect.

## Example deck

[Multiplayer example: Shared collectibles](https://s.castle.xyz/vpLYE2MtDTpA)

## Structure

- The character is a Shared, Player-controlled blueprint.
- The gem is a Shared, Session-controlled blueprint.
- The collision is checked by the gem, not by the player.
- When collected, the gem adds a tag '#add-gem' to the player. Once the player receives this tag, it self-applies whatever effect came from collecting the gem (in this case, changing the character to be bigger).

## Pitfalls

Why use the '#add-gem' tag at all? Another way to build this would be to have the Gem tell the player to change size during the collision. This won't always work, because the collision will be run from the gem's controlling device and not necessarily from the character's device. Since we want to modify the character, any modifications must happen from the player's device.

Why make the gem responsible for detecting collisions? Why not have the character detect them? Since the character is player-controlled, this could cause multiple players to claim the gem at the same time if they both detect a collision on their respective devices. Instead, we check for collision on the gem, which is session-controlled.


---

#### Detect when players join or leave {#multiplayer-examples-3-detect-player-joined}

# Detect when players join or leave

In this example, we have a multiplayer game where every player controls a character. There's also a session-controlled manager actor which always maintains information about the number of players in the session. When a player joins the session or leaves the session, we want to run logic on the manager actor.

## Example deck

[Multiplayer example: Detect when players join or leave](https://s.castle.xyz/DFB_XrvTwy0U)

## Structure

- The character is a Shared, Player-controlled blueprint.
- The manager is a Shared, Session-controlled blueprint which is initially placed in the scene from the belt.
- The character uses the Load/Unload triggers to add '#player-joined' and '#player-left' tags to the manager actor.

## Pitfalls and other approaches

Why use load and unload instead of create and destroy? Load and unload are special triggers that run on all devices in the session, not just the controlling device. In this case, the player who joined/left may not be controlled by the same device as the manager actor.

Instead of using triggers at all, another approach would be for the manager actor to constantly check 'The number of actors with tag #character' on an infinite repeat. This works if the only goal is to measure the number of players. The advantage of using load/unload triggers is that each instance of character could optionally pass player-specific information to the manager at the moment of joining or leaving.


---

#### Run local animations {#multiplayer-examples-4-run-local-animations}

# Run local animations

In this multiplayer example, we have a shared character that can collect a shared gem. When the gem is collected, we want to show a particle effect. The particle effect adds polish, but doesn't have any impact on the game. The particle effect should appear for all players and should animate smoothly.

For more context on building a collectible gem in a multiplayer game, see [Shared collectibles](shared-collectible).

## Example deck

[Multiplayer example: Run local animations](https://s.castle.xyz/DEsvJxMt3eOW)

## Structure

- The character and the gem are both shared.
- The particle blueprint is local (not shared).
- The gem uses the 'unload' trigger to create the particle effect on each device.

## Analysis

Why not use the 'destroy' trigger on the gem? The destroy trigger will only fire on the device that controls the gem (in this case, the session device). Therefore, only one player in the game would see the particle effect. The unload trigger solves this problem by firing on all devices.

Why not make the particle blueprint shared? Because it would suffer from lag when synced to non-controlling devices, and we want it to animate smoothly for everyone. The tradeoff we're making is that each player will see a separate, slightly different particle effect. It doesn't matter that the particle effect will look slightly different on each device, since it doesn't affect the gameplay at all.

If you wanted to make a particle effect occur when an object spawns, you could use this same pattern with the 'load' trigger.


---

#### Change shared state from "Repeat every N seconds" {#multiplayer-examples-5-repeat-every-interval}

# Change shared state from "Repeat every N seconds" 

Suppose we want to do some shared, session-wide work every N seconds, forever. In this multiplayer example, we're going to spawn shared gems in the scene every 5 seconds.

This pattern is suitable for events which always happen on an endless timer and don't depend on any particular action from one of the players. In a golfing game, we might want to ambiently change the wind direction every few minutes. In a fighting game, we might want to raise the level of the lava below the platform, or spawn new powerups in the arena.

## Example deck

[Multiplayer example: Change shared state from Repeat](https://s.castle.xyz/gqKbwSyX1rMn)

## Structure

- We have a session manager blueprint which is shared and session-controlled. One session manager is placed in the scene from the belt.
- The session manager has a rule like this:

'''
When this shared actor is loaded,
  Repeat every 5 seconds,
    If this shared actor is controlled by the current device,
      Create a gem
'''

For comparison, here's the analogous logic from a non-multiplayer game:

'''
When this is created,
  Repeat every 5 seconds,
    Create a gem
'''

## Analysis

Because the session manager is placed in the initial scene from the belt, 'When this is loaded' fires when the session starts. If the session is persisted from a Party, 'When this is loaded' also fires again when the session is resumed. We can't use 'When this is created' because it would only fire in the first case.

The 'loaded' trigger fires on every device in the session, including both the session-controlling device and all player-controlling devices. Therefore, we need to check 'If this shared actor is controlled by the current device' to make sure this rule is running on the session device before we attempt to spawn shared gems.


---

#### Send all players to a card {#multiplayer-examples-6-send-all-players-to-card}

# Send all players to a card

This multiplayer example demonstrates a situation where one player takes an action that causes all the players on the same card to be sent to another card in the deck.

## Example deck

[Multiplayer example: Send all players to card](https://s.castle.xyz/lfR2jZRRNENn)

## Structure

- Each player controls a shared character who can move around the card.
- There's a shared 'Door' actor.
- When any character collides with the door, the door creates an invisible, shared 'Next card sender' actor.
- The 'Next card sender' uses the 'Send player to card' response inside its 'Loaded' trigger.

## Pitfalls and limitations

Why not run 'Send player to card' inside the door's collision? Because the door is session-owned, and this response would only be run on the door's controlling device (the session device). That means whichever player happens to control the session would be sent to the next card, but everybody else would stay behind. Since 'When this shared actor is loaded' runs on all devices, all players are sent to the next card.

Note that this structure only works for players who are already on the same card when somebody touches the door. If someone else joins the session later, or if they're already in the session but viewing a different card, this rule won't run for them.




=====DOC=====


# Castle Library Reference

### Actor Functions

#### `castle.createActor("Blueprint name", x, y)` {#createActor}

Creates a new [actor](../reference/Actor) using a name of a [blueprint](../reference/Blueprint) and the initial x and y position. This returns an actor variable that you can use to access actor properties or pass into other functions.

```
-- There must be a blueprint named Wall for this to work
local newActor = castle.createActor("Wall", 0, 0)
newActor.layout.rotation = 45
```

#### `castle.destroyActor(Actor)` {#destroyActor}

Destroys an actor.

```
-- destroy the current actor
castle.destroyActor(my)
```

```
-- create an actor and then destroy it
local newActor = castle.createActor("Wall", 0, 0)

...

castle.destroyActor(newActor)
```

#### `castle.actorExists(Actor)` {#actorExists}

Returns `true` if the actor still exists in the scene, `false` if it has been destroyed or is invalid.

```
local enemy = castle.closestActorWithTag("enemy")
if castle.actorExists(enemy) then
  enemy.layout.x = 0
end
```

#### `castle.closestActorWithTag("tag")` {#closestActorWithTag}

Returns the closest actor with the tag, or `nil`.

```
local otherActor = castle.closestActorWithTag("wall")
otherActor.layout.rotation = 45
```

#### `castle.actorsWithTag("tag")` {#actorsWithTag}

Returns a table of all actors with the tag.

```
local otherActors = castle.actorsWithTag("wall")
for _, otherActor in ipairs(otherActors) do
    otherActor.layout.rotation = 45
end
```

#### `castle.numActorsWithTag("tag")` {#numActorsWithTag}

Returns the number of actors with the tag.

#### `castle.createTextBox("Message", action)` {#createTextBox}

Creates a [text box](../behaviors/Text#text-boxes) at the bottom of the screen. When the user taps the text box it disappears. `action` is optional and can be used to change the tap action -- currently the only supported value for `action` is `"none"` which causes the text box to not disappear on tap.

#### `castle.getTouches()` {#getTouches}

Returns a table of currently active touches. Each element of the table is a table with the following fields:

- `id`: A number that is unique to this touch and is never used again, even after this touch ends.
- `x`: The x coordinate of the touch position in the scene.
- `y`: The x coordinate of the touch position in the scene.
- `deltaX`: The change in the x coordinate of the touch position in the last update.
- `deltaY`: The change in the x coordinate of the touch position in the last update.
- `initialX`: The x coordinate of the position of the touch when it began.
- `initialY`: The x coordinate of the position of the touch when it began.
- `pressed`: A `boolean` -- whether the touch began this update. This is `true` only for one update.
- `released`: A `boolean` -- whether the touch was released this update. This is `true` only for one update. After that update, the touch is no longer returned by `castle.getTouches()`.
- `duration`: Time since the touch began in seconds.

The results are in order of oldest to latest touch.

For example, the following code prints to the log when a touch begins. This also works for all the touches in a multi-touch interaction.

```
local touches = castle.getTouches()
for _, touch in ipairs(touches) do
    if touch.pressed then
        print('touch: ' .. touch.x .. ', ' .. touch.y)
    end
end
```

#### `castle.getTouch(touchId)` {#getTouch}

Returns a table with the same fields as each element of `castle.getTouches()`. The `touchId` parameter is optional -- if it is given, it returns the currently active touch with that `id`, or `nil` if no such touch is active. If `touchId` is not given the oldest active touch is returned.

For example, the following code prints to the log when a touch begins. This only handles the first touch in a multi-touch interaction.

```
local touch = castle.getTouch()
if touch.pressed then
    print('touch: ' .. touch.x .. ', ' .. touch.y)
end
```

#### `castle.getActorsAtTouch(touchId)` {#getActorsAtTouch}

Returns a table of all the actors overlap with the given touch.

#### `castle.getDeviceTilt` {#getDeviceTilt}

Returns two values -- the `x` and `y` tilt of the device. These values change with the angle at which the user is holding the device.

For example, the following code lets the user control the actor by tilting the device. The actor is assumed to have dynamic motion.

```
function onUpdate(dt)
    local tiltX, tiltY = castle.getDeviceTilt()
    my.dynamicMotion.vx = tiltX
    my.dynamicMotion.vy = tiltY
end
```

#### `castle.getDeviceTiltX` {#getDeviceTiltX}

Returns the `x` tilt of the device.

#### `castle.getDeviceTiltY` {#getDeviceTiltY}

Returns the `y` tilt of the device.

### Text Functions

#### `castle.getTextInput(function(text, canceled) ... end)` {#getTextInput}

Prompts the player to input text with the device keyboard. If the player dismissed the keyboard, `canceled` is true. Otherwise, `text` contains the string they provided.

The user must be logged in, and the user must be playing in the app (not on web). The user must interact with the deck (i.e. touch it) at least once before the keyboard will show. If the user can't provide text for any reason, `canceled` is true.

```
-- pair this with e.g. "When this is tapped, send script message "askForText"

function onMessage(message, triggeringActor)
  if message == "askForText" then
    castle.getTextInput(function(text, canceled)
      if canceled then
        print("canceled")
      else
        local label = castle.actorsWithTag("label")[1]
        label.text.content = text
      end
    end)
  end
end
```

#### `castle.shareText(text)` {#shareText}

Presents an offer to the player to share `text`. The player can choose to share to other apps, to a party, as a comment, or copy it to the clipboard. Useful for sharing result strings (e.g. emoji grids).

A link to play the deck is included with the shared text.

```
-- share a Wordle-style result string
local result = "🟩🟨⬜⬜⬜\
🟩🟩🟨⬜⬜\
🟩🟩🟩🟩🟩"
castle.shareText(result)
```

### Rule Functions

#### `castle.sendTriggerMessage("Message string")` {#sendTriggerMessage}

[Triggers](../reference/Trigger) a [rule](../reference/Rule) that is listening for the script message event.

Select this in the triggers list:
![Script message trigger](./assets/script-message-trigger-list.png)

Listen for a specific message
![Script message trigger summary](./assets/script-message-trigger-summary.png)

```
-- This will trigger the rule
castle.sendTriggerMessage("TestMessage")
```

#### `castle.setRandomSeed(seed)` {#setRandomSeed}

Sets the seed used by random expressions in [rules](../reference/Rule). (This does not affect Lua `math.random()` calls; you can use `math.randomseed()` for those.) See [daily challenge pattern](../expressions/CurrentDate#daily-challenge-pattern) for a common use case combining this with `castle.getServerDate()`.

```
castle.setRandomSeed(12345)
```

### Variable Functions

#### `castle.updateTicker("ticker name", diff)` {#updateTicker}

Update a ticker with a diff. Tickers might behave inconsistently if you set them with absolute values. If you try to reset the ticker to 1 like this:

```
castle.updateTicker("ticker", 1 - castle.getVariable("ticker"))
```

it might work in some cases but will probably fail if a lot of people join your deck at the same time.

#### `castle.writeToLeaderboard(variableName, scope?, scopeParam?)` {#writeToLeaderboard}

Writes a variable's value to a [leaderboard](../reference/Leaderboard). By default this writes to a deck-global leaderboard for the variable, but you can optionally pass a scope (`"global"`, `"daily"`, `"card"`, or `"custom"`). See [Leaderboard scopes](../reference/Leaderboard#scopes) for details.

If the scope is `"daily"`, `scopeParam` is the timezone (`"player"` or `"Castle"`) for when the leaderboard should reset. If the scope is `"custom"`, `scopeParam` is an identifier for the custom scope (can include alphanumeric characters, `-`, and `_`).

```
castle.writeToLeaderboard("score")
castle.writeToLeaderboard("score", "daily", "player")
castle.writeToLeaderboard("score", "custom", "week-1")
```

#### `castle.showLeaderboard(variableName, type, label, scope?, scopeParam?)` {#showLeaderboard}

Shows a [leaderboard](../reference/Leaderboard) to the player. `type` is `"high"` or `"low"` to sort highest-first or lowest-first, and `label` is what to show on the leaderboard. The optional `scope` and `scopeParam` work the same as [writeToLeaderboard](#writeToLeaderboard).

A dynamic `label` must always evaluate to the same value per combination of variable and scope.

```
castle.showLeaderboard("score", "high", "High Scores")
castle.showLeaderboard("score", "high", "Today's Best", "daily", "player")
castle.showLeaderboard("score", "low", "Fastest Times", "custom", "week-1")
```

#### `castle.fetchLeaderboardData(config, callback)` {#fetchLeaderboardData}

Fetches [leaderboard](../reference/Leaderboard) entries and passes them to `callback`. Useful for displaying the top players and their scores from script, or for feeding into [`castle.avatar.setToLeaderboardEntry`](#setToLeaderboardEntry).

`config` is a table with:

- `variable` (required): the variable whose leaderboard to fetch.
- `type` (required): `"high"` or `"low"` to sort highest-first or lowest-first.
- `scope` (optional, default `"global"`): `"global"`, `"daily"`, `"card"`, or `"custom"`. See [Leaderboard scopes](../reference/Leaderboard#scopes).
- `timezone` (optional, for `"daily"`): `"player"` or `"server"` (defaults to `"server"`).
- `customScope` (optional, for `"custom"`): the custom scope identifier.
- `cardId` (optional, for `"card"`): override the card id.
- `day` (optional, for `"daily"`): override the day.

The `callback` receives a data table:

```
{
  list = {
    { place = 1, value = 1000, username = "alice" },
    { place = 2, value = 900, username = "bob" },
    ...
  }
}
```

Results are cached per scope and reused by [`castle.avatar.setToLeaderboardEntry`](#setToLeaderboardEntry). Calls are rate-limited per scene — repeated calls may return cached data instead of re-fetching.

```
-- fetch top high scores and show the top 3 usernames
castle.fetchLeaderboardData({ variable = "score", type = "high" }, function(data)
  for i = 1, math.min(3, #data.list) do
    local entry = data.list[i]
    print(entry.place .. ". " .. entry.username .. " — " .. entry.value)
  end
end)
```

### Time & Date Functions

#### `castle.getTime()` {#getTime}

Returns the time elapsed since the card started, in seconds.

#### `castle.runAfterDelay(delay in seconds, function)` {#runAfterDelay}

Runs the function after a delay.

```
castle.runAfterDelay(3.0, function()
  -- this will run after 3 seconds
  my.layout.x = 1
end)
```

See [this tutorial](./tutorials/5-timing.md#castlerunafterdelay) for more examples.

#### `castle.repeatAtInterval(interval in seconds, function)` {#repeatAtInterval}

Runs the function after a delay repeatedly.

```
castle.repeatAtInterval(3.0, function()
  -- this will run after 3 seconds, after 6 seconds, after 9 seconds, etc...
  my.layout.rotation = my.layout.rotation + 10
end)
```

See [this tutorial](./tutorials/5-timing.md#castlerepeatatinterval) for more examples.

#### `castle.stopRepeat(handle from repeatAtInterval)` {#stopRepeat}

Stops a repeat created by [castle.repeatAtInterval](#repeatAtInterval).

```
local repeatHandle = castle.repeatAtInterval(3.0, function()
  my.layout.rotation = my.layout.rotation + 10
end)

...

-- my.layout.rotation will stop updating once this is called
castle.stopRepeat(repeatHandle)
```

See [this tutorial](./tutorials/5-timing.md#castlerepeatatinterval) for more examples.

#### `castle.sleep(seconds)` {#sleep}

:::warning

We recommend not using this. It will prevent the rest of your script (including onUpdate and onMessage) from running until it returns. You can almost always perform the same logic with a combination of the other time functions.

:::

Pauses the entire script for the number of seconds.

#### `castle.getServerTime()` {#getServerTime}

Returns the current synced server time as a Unix timestamp (seconds).

#### `castle.getServerDate(format?, timezone?)` {#getServerDate}

Similar to Lua's `os.date()` but uses synced server time instead of local device time. See also: [Dates and daily games](../expressions/CurrentDate). The first parameter is a format string (same as `os.date` -- use `"*t"` to get a table). The second parameter is the timezone to use (`"player"` or `"Castle"`).

When returning a table, all standard `os.date` fields are included plus `daysSinceCastleEpoch`. Think of this as a "day number" that increments each day, useful for daily games or calculating diffs.

```
local date = castle.getServerDate("*t", "player")
print("Day number: " .. date.daysSinceCastleEpoch)

-- use the day number for daily content
local dailyLevel = (date.daysSinceCastleEpoch % 10) + 1
```

### Card functions

#### `castle.restartCard()` {#restartCard}

Restart the card.

#### `castle.isInScreen(screen)` {#isInScreen}

Checks whether the deck is being played in a certain screen. `screen` is one of `feed`, `party`, or `editor`.

### Multiplayer functions

The following functions only work for [multiplayer](../multiplayer/introduction) decks.

#### `castle.getUsersInParty()` {#getUsersInParty}

When the deck is being played in a [party](../reference/Party), returns the list of users in the containing party. Each user is a table containing `{ username, userId, isActive }`. `isActive` indicates whether the player is currently present in the session.

You can use [`castle.isInScreen("party")`](#isInScreen) to check whether the deck is being played in a party.

#### `castle.getCurrentUser()` {#getCurrentUser}

Returns a user in the same format as `getUsersInParty()`, but for the current player only.

#### `castle.numberOfPlayersInSession()` {#numberOfPlayersInSession}

Returns the number of players in the current multiplayer session. Returns `0` if the deck is not multiplayer.

#### `castle.getSessionId()` {#getSessionId}

Returns the current multiplayer session ID as a string. Returns an empty string `""` if the deck is not in a multiplayer session.

#### `castle.sendPartyMessage(message, useScreenshot)` {#sendPartyMessage}

Sends a message string to the party. If `useScreenshot` is `true`, a screenshot of the current scene is included with the message. The `useScreenshot` parameter is optional and defaults to `false`.

### Storage functions

Storage lets you save data that persists across plays of your deck. Each user gets their own storage for each deck, so different players won't overwrite each other's data.

In [multiplayer](../multiplayer/introduction) decks, storage is scoped per-[session](../multiplayer/sessions) and per-user. Each player has their own storage within the session. The [session-controlling device](../multiplayer/sessions#session-controlling-device) has its own scope (also per-session) separate from the players. A new session starts with fresh storage for all players and the session-controlling device.

Storage works the same when playing from the editor — you can save, load, and remove data just like normal play.

You can store strings, numbers, booleans, nil, and tables. Tables can't contain functions, and can't refer back to themselves:

```
local t = { score = 10 }
t.self = t
castle.saveStorage("data", t)  -- error: table refers back to itself
```

#### `castle.saveStorage(key, value)` {#saveStorage}

Saves a value to storage under the given key.

```
castle.saveStorage("highScore", 42)
castle.saveStorage("playerName", "alice")
castle.saveStorage("settings", { volume = 0.8, difficulty = "hard" })
```

#### `castle.loadStorage(key)` {#loadStorage}

Returns the stored value for the given key, or `nil` if no value has been saved for that key.

```
local score = castle.loadStorage("highScore")    -- 42 (number)
local name = castle.loadStorage("playerName")    -- "alice" (string)
local settings = castle.loadStorage("settings")  -- {volume = 0.8, difficulty = "hard"} (table)
```

#### `castle.removeStorage(key)` {#removeStorage}

Removes a key from storage.

```
castle.removeStorage("highScore")
```

### Shared storage functions

Shared storage lets your deck save data that other plays can see. It's useful for async-multiplayer features in single-player decks.

All shared storage operations take a `scope` argument:

- `"user"` — per-user storage. Each user gets a separate storage. A user can only write to their own, but any user can read any user's.
- `"deck"` — shared across all users. Contains the latest value saved from any device.

To read values a callback function is used that is called with the result when the result is ready. Values can be the same types as `saveStorage` (strings, numbers, booleans, nil, tables).

#### `castle.saveSharedStorage(scope, key, value)` {#saveSharedStorage}

Saves a value into shared storage. For `scope = "user"` the write goes to your own storage.

```
castle.saveSharedStorage("user", "replay", replayData)
castle.saveSharedStorage("deck", "fastestLap", { time = 12.34, userId = castle.getCurrentUser().userId })
```

#### `castle.loadSharedStorage(scope, key, callback)` {#loadSharedStorage}

Reads a value from shared storage. For `scope = "user"` this reads your own storage. The callback is called with the stored value, or `nil` if no value has been saved.

```
castle.loadSharedStorage("deck", "fastestLap", function(record)
  if record then
    print("today's best:", record.time, "by user", record.userId)
  end
end)
```

#### `castle.loadSharedStorage(scope, userId, key, callback)` {#loadSharedStorageForUser}

Reads another user's per-user storage. Only meaningful with `scope = "user"`.

```
castle.loadSharedStorage("user", record.userId, "replay", function(replay)
  if replay then playReplay(replay) end
end)
```

#### `castle.removeSharedStorage(scope, key)` {#removeSharedStorage}

Removes a key from shared storage. For `scope = "user"` this only clears your own storage.

```
castle.removeSharedStorage("user", "replay")
castle.removeSharedStorage("deck", "fastestLap")
```

### Physics Functions

These functions let you query the physics world for actors by position, shape, or ray.

All query functions accept an optional last argument `{ tag = "tagName" }` to filter results to only actors with that tag.

#### `castle.physics.queryPoint(x, y, options?)` {#queryPoint}

Returns a table of all actors whose physics shape overlaps the point `(x, y)`.

```
local actors = castle.physics.queryPoint(0, 0)
for _, actor in ipairs(actors) do
  castle.destroyActor(actor)
end

-- only actors tagged "enemy"
local enemies = castle.physics.queryPoint(0, 0, { tag = "enemy" })
```

#### `castle.physics.queryCircle(x, y, radius, options?)` {#queryCircle}

Returns a table of all actors whose physics shape overlaps a circle centered at `(x, y)` with the given `radius`.

```
local nearby = castle.physics.queryCircle(my.layout.x, my.layout.y, 3)

-- only walls within range
local walls = castle.physics.queryCircle(my.layout.x, my.layout.y, 5, { tag = "wall" })
```

#### `castle.physics.queryBox(x, y, w, h, options?)` {#queryBox}

Returns a table of all actors whose physics shape overlaps an axis-aligned box centered at `(x, y)` with width `w` and height `h`.

```
local actors = castle.physics.queryBox(0, 0, 10, 5)
```

#### `castle.physics.raycast(x1, y1, x2, y2, options?)` {#raycast}

Casts a ray from `(x1, y1)` to `(x2, y2)` and returns the first actor hit, or `nil` if nothing was hit. The result is a table with these fields:

- `actor` — the actor that was hit
- `x`, `y` — the hit point in world coordinates
- `normalX`, `normalY` — the surface normal at the hit point
- `fraction` — how far along the ray the hit occurred (0–1)

```
local hit = castle.physics.raycast(my.layout.x, my.layout.y, target.x, target.y)
if hit then
  print("hit actor at " .. hit.x .. ", " .. hit.y)
  print("normal: " .. hit.normalX .. ", " .. hit.normalY)
end

-- only hit walls
local hit = castle.physics.raycast(0, 0, 10, 0, { tag = "wall" })
```

#### `castle.physics.raycastAll(x1, y1, x2, y2, options?)` {#raycastAll}

Like `raycast`, but returns a table of all actors hit along the ray (sorted by distance). Each entry has the same fields as `raycast`.

```
local hits = castle.physics.raycastAll(0, 0, 10, 0)
for _, hit in ipairs(hits) do
  print("hit " .. tostring(hit.actor) .. " at fraction " .. hit.fraction)
end
```

### Physics Joint Functions

Joints connect two actors together with a physical constraint. All joint functions take two actor arguments and an optional options table. They return a joint object with a `joint:destroy()` method. Destroying the joint removes the constraint; it is safe to call `destroy()` more than once.

#### `castle.physics.newRevoluteJoint(actorA, actorB, options?)` {#newRevoluteJoint}

Creates a revolute (pivot/hinge) joint. The two actors are pinned to a shared anchor point and can rotate freely around it. Options:

- `anchorX`, `anchorY` — world-space anchor position (defaults to the midpoint between the two actors)
- `motorSpeed` — target rotation speed in degrees per second
- `maxMotorTorque` — maximum torque the motor can apply
- `limits` — `{lowerAngle, upperAngle}` in degrees to cap the rotation range

```
-- spin actorB around actorA like a wheel
local joint = castle.physics.newRevoluteJoint(actorA, actorB, {
  motorSpeed = 180,
  maxMotorTorque = 50,
})

-- door hinge that can only open 90 degrees
local hinge = castle.physics.newRevoluteJoint(frame, door, {
  anchorX = 0, anchorY = 0,
  limits = {0, 90},
})
```

#### `castle.physics.newDistanceJoint(actorA, actorB, options?)` {#newDistanceJoint}

Creates a distance joint that keeps two actors at a fixed distance from each other (like a rigid rod or a spring). Options:

- `length` — target distance in world units (defaults to the current distance between the actors)
- `frequency` — spring oscillation frequency in Hz; `0` means rigid (default)
- `damping` — damping ratio for the spring (`0` = no damping, `1` = critically damped)

```
-- rigid rod holding two actors apart
local rod = castle.physics.newDistanceJoint(actorA, actorB, { length = 3 })

-- springy connection
local spring = castle.physics.newDistanceJoint(actorA, actorB, {
  length = 2,
  frequency = 1.5,
  damping = 0.05,
})
```

#### `castle.physics.newPrismaticJoint(actorA, actorB, options?)` {#newPrismaticJoint}

Creates a prismatic (slider) joint. The two actors are constrained to move along a single axis relative to each other, like a piston or rail. Options:

- `axis` — `{x, y}` direction vector for the slide axis (defaults to `{1, 0}`, i.e. horizontal)
- `motorSpeed` — target sliding speed in world units per second
- `maxMotorForce` — maximum force the motor can apply
- `limits` — `{lowerTranslation, upperTranslation}` in world units to cap the slide range

```
-- vertical sliding platform
local slider = castle.physics.newPrismaticJoint(anchor, platform, {
  axis = {0, 1},
  motorSpeed = 2,
  maxMotorForce = 500,
  limits = {-3, 3},
})
```

#### `castle.physics.newWeldJoint(actorA, actorB, options?)` {#newWeldJoint}

Creates a weld joint that rigidly locks two actors together. Options:

- `anchorX`, `anchorY` — world-space anchor position (defaults to the midpoint)
- `frequency` — softness frequency in Hz; `0` means perfectly rigid (default)
- `damping` — damping ratio for soft welds

```
-- glue two actors together permanently
local weld = castle.physics.newWeldJoint(bodyA, bodyB)

-- soft weld (acts like a stiff spring)
local soft = castle.physics.newWeldJoint(bodyA, bodyB, {
  frequency = 8,
  damping = 0.7,
})
```

#### `castle.physics.newRopeJoint(actorA, actorB, options?)` {#newRopeJoint}

Creates a rope joint that enforces a maximum distance between two actors. Unlike a distance joint, the actors can be closer than `length` — only pulling apart beyond `length` is constrained. Options:

- `length` — maximum allowed distance (defaults to the current distance between the actors)

```
-- actors can swing together but can't drift further than 5 units apart
local rope = castle.physics.newRopeJoint(anchor, bob, { length = 5 })
```

#### `joint:destroy()` {#joint-destroy}

Removes the joint constraint. The actors are no longer connected. Safe to call multiple times.

```
local joint = castle.physics.newRevoluteJoint(actorA, actorB)
-- ... later ...
joint:destroy()
```

### Coroutine Functions

Coroutines let you write sequential, time-based logic without splitting code across multiple callbacks. A coroutine runs alongside other code — when it pauses (via `wait`, `waitUntil`, etc.), the rest of the game keeps running.

#### `castle.co.start(function)` {#co-start}

Starts a coroutine that runs the given function. Multiple coroutines can run at the same time.

```
castle.co.start(function()
  print("step 1")
  castle.co.wait(1.0)
  print("step 2, one second later")
end)
```

#### `castle.co.wait(seconds)` {#co-wait}

Pauses the current coroutine for the given number of seconds. Other coroutines and the rest of the game continue running while waiting.

```
castle.co.start(function()
  my.layout.x = 0
  castle.co.wait(2.0)
  my.layout.x = 5
end)
```

#### `castle.co.waitUntil(function)` {#co-waitUntil}

Pauses the current coroutine until the given function returns `true`.

```
local playerReady = false

castle.co.start(function()
  castle.co.waitUntil(function() return playerReady end)
  print("player is ready!")
end)
```

#### `castle.co.waitFor(eventName)` {#co-waitFor}

Pauses the current coroutine until another coroutine calls `castle.co.fireEvent` with the same event name. Returns the data passed to `fireEvent`.

```
castle.co.start(function()
  -- wait for a "hit" event from another coroutine
  local data = castle.co.waitFor("hit")
  print("hit by: " .. tostring(data.source))
end)
```

#### `castle.co.fireEvent(eventName, data)` {#co-fireEvent}

Fires a named event, waking any coroutine that is waiting on it with `waitFor`. `data` is passed back as the return value of `waitFor`.

```
castle.co.start(function()
  castle.co.wait(0.5)
  castle.co.fireEvent("hit", { source = "enemy" })
end)
```

#### `castle.co.parallel(...)` {#co-parallel}

Runs multiple functions as concurrent coroutines and waits until all of them finish.

```
castle.co.start(function()
  castle.co.parallel(
    function()
      castle.co.wait(1.0)
      print("branch A done")
    end,
    function()
      castle.co.wait(2.0)
      print("branch B done")
    end
  )
  print("both branches done")  -- runs after 2 seconds
end)
```

### Events Functions

The events system lets actors communicate with each other using named events. Any actor can emit an event and any actor can listen for it.

#### `castle.events.emit(name, data)` {#events-emit}

Emits a named event with the given data table. All listeners registered with `on` or `once` for this event name are called.

```
castle.events.emit("coinCollected", { value = 10 })
castle.events.emit("playerDied", {})
```

#### `castle.events.on(name, function)` {#events-on}

Registers a listener function for the named event. Returns an unsubscribe function — call it to stop receiving the event.

```
-- listen for score events
castle.events.on("scoreUp", function(data)
  print("score increased by " .. data.amount)
end)

-- store the unsubscribe function to remove the listener later
local unsub = castle.events.on("tick", function(data)
  print("tick")
end)

-- stop listening
unsub()
```

#### `castle.events.once(name, function)` {#events-once}

Like `on`, but the listener is automatically removed after the first time it fires.

```
castle.events.once("gameStart", function(data)
  print("game started!")
end)
```

### Analytics Functions

#### `castle.logAnalyticsRecord(id, intProperty1?, ..., intProperty5?)` {#logAnalyticsRecord}

Logs a **Record**-type [analytics](../reference/Analytics) event. `id` is the numeric ID of an event — this is autogenerated when you define the event and is listed in the **Analytics** tab when you select a deck under **Create**. You can copy it by tapping into the event definition. The integer property arguments are optional and correspond to the named properties defined on the event, in order. At most 10 records can be logged per deck play.

```
local LEVEL_FINISHED = 1482  -- copy this ID from the Analytics tab
castle.logAnalyticsRecord(LEVEL_FINISHED, currentLevel, score, elapsedTime)
```

```
-- event with no properties
local TUTORIAL_COMPLETE = 1097
castle.logAnalyticsRecord(TUTORIAL_COMPLETE)
```

#### `castle.logAnalyticsCounter(id)` {#logAnalyticsCounter}

Increments a **Counter**-type [analytics](../reference/Analytics) event. `id` is the numeric ID of an event — see [`castle.logAnalyticsRecord`](#logAnalyticsRecord) for how to find it. The counter is incremented by one each time this is called, and the total is logged automatically when the deck play ends. Counters have no per-play limit on increments.

```
local COINS_COLLECTED = 1521
castle.logAnalyticsCounter(COINS_COLLECTED)
```

### Avatar Functions

[Avatars](../reference/Avatar) are drawing layers on an actor that show a user's profile photo. These functions set which user an avatar shows.

#### `castle.avatar.setToCurrentUser(actor)` {#setToCurrentUser}

Sets the avatar to show the local player (the user running this device).

```
-- when created, show the local player's photo
function onCreate()
  castle.avatar.setToCurrentUser(self)
end
```

#### `castle.avatar.setToOwner(actor)` {#setToOwner}

Sets the avatar to show the player whose device owns this actor in [multiplayer](../multiplayer/introduction).

```
-- show whichever player controls this token
function onCreate()
  castle.avatar.setToOwner(self)
end
```

#### `castle.avatar.setToUser(actor, userId)` {#setToUser}

Sets the avatar to show a specific user in the current session, by `userId` (as returned from [`castle.getUsersInParty`](#getUsersInParty)).

#### `castle.avatar.setToLeaderboardEntry(actor, config, rank)` {#setToLeaderboardEntry}

Sets the avatar to show the user at `rank` (1-based) in a cached leaderboard. `config` is the same table shape as [`castle.fetchLeaderboardData`](#fetchLeaderboardData), which you must call first to populate the cache. If the cache is missing or `rank` is out of range, the avatar is left unchanged.

```
-- show the avatars of the top 3 high-score players on three avatar actors tagged
-- "podium-1", "podium-2", "podium-3"
castle.fetchLeaderboardData({ variable = "score", type = "high" }, function(data)
  for i = 1, 3 do
    local a = castle.actorsWithTag("podium-" .. i)[1]
    if a then
      castle.avatar.setToLeaderboardEntry(a, { variable = "score", type = "high" }, i)
    end
  end
end)
```

#### `castle.avatar.getUser(actor)` {#getUser}

Returns a table `{ username, userId, isActive }` for the user this avatar currently shows, or `nil` if no user is set (or the user is no longer in the session).

```
-- print the username of whoever this avatar shows
local user = castle.avatar.getUser(self)
if user then
  print("Avatar shows: " .. user.username)
end
```

### Dictionary Functions

These functions check strings against Castle's built-in English dictionary. Both return `false` if the string contains any character outside `[A-Za-z]`.

#### `castle.dictionary.contains(word)` {#dictionary-contains}

Returns `true` if `word` is a valid word in the dictionary, `false` otherwise.

```
castle.dictionary.contains("hello")  -- true
castle.dictionary.contains("xyzzy")  -- false
```

#### `castle.dictionary.hasPrefix(prefix)` {#dictionary-hasPrefix}

Returns `true` if at least one word in the dictionary begins with `prefix` (including the case where `prefix` is itself a full word), `false` otherwise. Returns `true` when `prefix` is the empty string.

```
castle.dictionary.hasPrefix("hel")    -- true
castle.dictionary.hasPrefix("hello")  -- true
castle.dictionary.hasPrefix("xqz")    -- false
```

# Castle Variables

Castle scripts are able to interact with the same Castle [variables](../../reference/Variable) used in [Rules](../../reference/Rule).

## Deck Variables

You can access any deck play or persistent variables using `deck.variables.`. Here's an example where we add 1 to the variable "var1" every frame:



As you can see in the example above, we can both read and write the variable.

## Local Variables

Scripts can also access local variables. Here's an example of setting a deck variable from a local variable:



## Tickers

Tickers can be read the same way as deck variables, but you can't update a ticker by setting it directly. You can use [`castle.updateTicker`](../castle-library-reference#updateTicker) to update a ticker.




## Actor Variables

You can also read and write local variables on any actor handle — not just `my`. This works with `triggeringActor`, actors returned by `castle.actorsWithTag()`, `castle.closestActorWithTag()`, `castle.createActor()`, etc.

```
function onMessage(message, triggeringActor)
  -- read a local variable from the actor that sent the message
  local hp = triggeringActor.variables.health
  triggeringActor.variables.health = hp - 10
end
```

```
-- read/write local variables on tagged actors
local enemies = castle.actorsWithTag("enemy")
for _, enemy in ipairs(enemies) do
  enemy.variables.alerted = true
end
```

# Actor Reference

## Behaviors

### [Layout](../behaviors/Layout)

#### `layout.x` {#layout.x}

The X position.

#### `layout.y` {#layout.y}

The Y position.

#### `layout.rotation` {#layout.rotation}

The rotation in degrees.

#### `layout.widthScale` {#layout.widthScale}

The width scale. Can be set to negative to flip the actor horizontally.

#### `layout.heightScale` {#layout.heightScale}

The height scale. Can be set to negative to flip the actor vertically.

#### `layout.visible` {#layout.visible}

Is the actor is visible or not.

### [Drawing](../reference/Art)

#### `drawing.currentFrame` {#drawing.currentFrame}

The current frame of the actor. Setting this changes the frame.

#### `drawing.playMode` {#drawing.playMode}

Controls how the drawing animates. Must be one of: "still", "play once", "loop".

#### `drawing.framesPerSecond` {#drawing.framesPerSecond}

The speed of the animation if [`drawing.playMode`](#drawing.playMode) is set to "play once" or "loop".

#### `drawing.loopStartFrame` {#drawing.loopStartFrame}

The first frame of the loop if [`drawing.playMode`](#drawing.playMode) is set to "play once" or "loop".

#### `drawing.loopEndFrame` {#drawing.loopEndFrame}

The last frame of the loop if [`drawing.playMode`](#drawing.playMode) is set to "play once" or "loop".

#### `drawing.opacity` {#drawing.opacity}

The opacity represented as a number between 0 and 1.

#### `drawing.initialFrame` {#drawing.initialFrame}

The frame that the drawing starts at when the actor is created. This is only useful for reading the initial frame. For setting the current frame, use [`drawing.currentFrame`](#drawing.currentFrame).

### [Text](../behaviors/Text)

#### `text.content` {#text.content}

#### `text.fontSize` {#text.fontSize}

### [Fixed Motion](../behaviors/Motion)

These properties only apply to actors that have Motion set to Fixed in the Movement tab.

#### `fixedMotion.vx` {#fixedMotion.vx}

The X velocity.

#### `fixedMotion.vy` {#fixedMotion.vy}

The y velocity.

#### `fixedMotion.rotationsPerSecond` {#fixedMotion.rotationsPerSecond}

The rotational velocity.

#### `fixedMotion.enabled` {#fixedMotion.enabled}

Is fixed motion enabled. Only works if fixed motion has been added in the editor.

### [Dynamic Motion](../behaviors/Motion)

These properties only apply to actors that have Motion set to Dynamic in the Movement tab.

#### `dynamicMotion.vx` {#dynamicMotion.vx}

The x velocity.

#### `dynamicMotion.vy` {#dynamicMotion.vy}

The y velocity.

#### `dynamicMotion.rotationSpeed` {#dynamicMotion.rotationSpeed}

The rotational velocity.

#### `dynamicMotion.density` {#dynamicMotion.density}

#### `dynamicMotion.enabled` {#dynamicMotion.enabled}

Is dynamic motion enabled. Only works if dynamic motion has been added in the editor.

### [Gravity](../behaviors/Gravity)

#### `gravity.strength` {#gravity.strength}

#### `gravity.enabled` {#gravity.enabled}

Is gravity enabled. Only works if gravity has been added in the editor.

### [Bounce](../behaviors/Bounce)

#### `bounce.rebound` {#bounce.rebound}

#### `bounce.enabled` {#bounce.enabled}

Is bounce enabled. Only works if bounce has been added in the editor.

### Friction

#### `friction.amount` {#friction.amount}

#### `friction.enabled` {#friction.enabled}

Is friction enabled. Only works if friction has been added in the editor.

### [Slow Down](../behaviors/Slowdown)

#### `slowDown.translation` {#slowDown.translation}

#### `slowDown.rotation` {#slowDown.rotation}

#### `slowDown.enabled` {#slowDown.enabled}

Is slow down enabled. Only works if slow down has been added in the editor.

### Speed Limit

#### `speedLimit.maxSpeed` {#speedLimit.maxSpeed}

#### `speedLimit.enabled` {#speedLimit.enabled}

Is speed limit enabled. Only works if speed limit has been added in the editor.

### Axis Lock

#### `axisLock.rotates` {#axisLock.rotates}

A `boolean` representing whether the actor can rotate.

#### `axisLock.enabled` {#axisLock.enabled}

Is axis lock enabled. Only works if axis lock has been added in the editor.

### [Analog Stick](../behaviors/AnalogStick)

#### `analogStick.speed` {#analogStick.speed}

#### `analogStick.turnFriction` {#analogStick.turnFriction}

#### `analogStick.axes` {#analogStick.axes}

Must be one of: "x", "y", "x and y".

#### `analogStick.enabled` {#analogStick.enabled}

Is analog stick. Only works if analog stick has been added in the editor.

### [Slingshot](../behaviors/Slingshot)

#### `slingshot.speed` {#slingshot.speed}

#### `slingshot.enabled` {#slingshot.enabled}

Is slingshot enabled. Only works if slingshot has been added in the editor.

### Counter

#### `counter.value` {#counter.value}

#### `counter.enabled` {#counter.enabled}

Is counter enabled. Only works if counter has been added in the editor.

### [Camera](../reference/Camera)

#### `camera.zoom` {#camera.zoom}

#### `camera.angle` {#camera.angle}

#### `camera.enabled` {#camera.enabled}

Is camera enabled. Only works if camera has been added in the editor.

### [Tags](../reference/Tag)

#### `actor:hasTag("tag")` {#hasTag}

Returns whether the actor has the given tag.

This function only accepts one tag to check for. To check for multiple tags use `actor:hasTag("first") and actor:hasTag("second")` to check if all the tags are present, or `actor:hasTag("first") or actor:hasTag("second")` to check if just one of the tags is present.

#### `actor:addTag("tag")` {#addTag}

Adds the tag to the actor.

This function accepts multiple parameters, so you can add multiple tags with `actor:addTag("first", "second")`

#### `actor:removeTag("tag")` {#removeTag}

Removes the tag from the actor.

#### `actor:getTags()` {#getTags}

Returns the list of tags this actor has.

### [Tilt](../behaviors/Tilt)

#### `tilt.acceleration` {#tilt.acceleration}

#### `tilt.axes` {#tilt.axes}

Must be one of: "x", "y", "x and y".

#### `tilt.enabled` {#tilt.enabled}

Is tilt enabled. Only works if tilt has been added in the editor.

### Face Tracking

#### `faceTracking.featureType` {#faceTracking.featureType}

Must be one of: "left eye", "right eye", "nose", "mouth".

#### `faceTracking.offsetX` {#faceTracking.offsetX}

#### `faceTracking.offsetY` {#faceTracking.offsetY}

#### `faceTracking.enabled` {#faceTracking.enabled}

Is face tracking enabled. Only works if face tracking has been added in the editor.

## Functions

These functions are called on actors as `actor:function()`. Note that you need to use a `:` and not a `.`. For example: `my:speed()`.

#### `actor:speed()` {#speed}

The speed of an actor.

#### `actor:angleOfMotion()` {#angleOfMotion}

The angle that the actor is moving at. When the actor is moving horizontally to the right this returns `0`. When the actor is moving vertically upward this returns `-90`.

#### `actor:distanceTo(other)` {#distanceTo}

The distance between `actor` and `other` (where `other` is also an actor).

#### `actor:angleTo(other)` {#angleTo}

The angle between `actor` and `other` (where `other` is also an actor) in degrees. When `other` is to the right of `actor` with the same `y` value this returns `0`, and when `other` is above `actor` at the same `x` value this returns `-90`.

#### `actor:faceDirectionOfMotion(amount)` {#faceDirectionOfMotion}

Rotates the actor to face the direction in which it is moving.

The `amount` is optional -- it causes the actor to rotate partway to the target direction rather than fully. An `amount` of `0.5` rotates the actor halfway to the target. If this function is being called every update, a small `amount` like `0.01` causes the actor to rotate smoothly to the target. An amount of `1.0` rotates the actor fully to the target immediately (the default). And an amount of `0` doesn't rotate the actor at all.

#### `actor:moveToFront(amount)` {#moveToFront}

Puts the actor in front of all other actors.

#### `actor:moveToBack(amount)` {#moveToBack}

Puts the actor behind all other actors.

#### `actor:followWithCamera(amount)` {#followWithCamera}

Sets this actor as the target of the camera. The camera is the viewport into the scene. This can be used to follow the actor as it goes off-screen.

#### `actor:isColliding("tag")` {#isColliding}

Returns whether the actor is colliding another actor with the given tag.

The tag parameter is optional -- if it's not given, the function returns whether the actor is colliding with any other actor regardless of tag.

#### `actor:getCollidingActors("tag")` {#getCollidingActors}

Returns a table of all actors that are colliding this actor that have the given tag.

The tag parameter is optional -- if it's not given, the function returns all of the actors that are colliding with this actor, regardless of tag.

#### `actor:getBlueprintName()` {#getBlueprintName}

The blueprint name of this actor.

#### `actor:getCreatorActor()` {#getCreatorActor}

Returns the actor that created this actor (via `castle.createActor`), or `nil` if there is no creator.

```
-- move toward the actor that created me
local creator = my:getCreatorActor()
if creator then
  local angle = my:angleTo(creator)
  my.dynamicMotion.vx = math.cos(math.rad(angle)) * 5
  my.dynamicMotion.vy = math.sin(math.rad(angle)) * 5
end
```

#### `actor:isInCameraViewport()` {#isInCameraViewport}

Returns whether the actor is currently within the camera viewport.

### Messaging

#### `actor:sendMessage(message, data)` {#sendMessage}

Sends a message to this actor's script. The actor's `onMessage` handler will be called with the given `message` string, the sending actor as `triggeringActor`, and `data` (which can be a table, string, number, or `nil`).

The `data` parameter is optional. If not provided, `data` will be `nil` in the receiving actor's `onMessage` handler. The data is passed by reference, not copied.

```
-- in the key's script: when colliding with the player, send it our color
function onUpdate(dt)
  local player = castle.closestActorWithTag("player")
  if player and my:isColliding("player") then
    player:sendMessage("pickedUpKey", { color = "red" })
    castle.destroyActor(my)
  end
end
```

```
-- in the player's script: receive the key color
function onMessage(message, triggeringActor, data)
  if message == "pickedUpKey" and data then
    print("Got the " .. data.color .. " key!")
  end
end
```

## Multiplayer functions

The following functions only work for multiplayer [shared actors](../multiplayer/shared-blueprints).

#### `actor:getSharedOwnerUser()` {#getSharedOwnerUser}

Gets the user whose device owns this actor. The user is in the format `{ username, userId, isActive }`. For more information, see [`castle.getUsersInParty()`](castle-library-reference#getUsersInParty).

The username value can also be accessed by writing `$username` in the content of a shared [Text](../behaviors/Text) actor.

#### `actor:isSharedOwnedByPlayer()` {#isSharedOwnedByPlayer}

Returns whether this shared actor is owned by the current player.

# Handlers

Castle calls a few different functions on the script while your [deck](../../reference/Deck) runs.


## onCreate()

The `onCreate` handler is called when the [actor](../../reference/Actor) is created. Adding code to `onCreate` will usually behave the same as if you put that code at the top level, but putting it in `onCreate` makes it easier for Castle to know which code is necessary to run when creating new actors.

This example is similar to the previous example, but we are using the `onCreate` handler instead of running the code at the top level.



## onUpdate()

The `onUpdate()` handler is called every frame. You should use this handler when you want to continuously move an actor, or continuously check the value of something, such as your position or a variable.

`onUpdate()` gets called with one argument called `dt`. This represents the number of seconds that have passed since `onUpdate` was last called. This is usually a small number, such as `0.016`. You can use `dt` to make things move smoothly, even if your deck runs at different frames per second on different phones.

Here's an example of using `onUpdate()` to rotate the wall:



## onMessage()

The `onMessage` handler is used to pass messages from Castle [rules](../../reference/Rule) into the script. 

This time we added a rule to the Wall blueprint. The rule looks like this:


Now we can listen for this message in the script. Try tapping the wall in this example:



`onMessage` has three arguments: `message`, `triggeringActor`, and `data`

`message` is the string that you wrote in rules. So in this case, `message` will be set to "Hello". You can send [Castle variables](../../reference/Variable) in the message by doing "$variableName", just like with [Text blueprints](../../behaviors/Text).

`triggeringActor` is an Actor type. You can use this to get information about the actor that sent the message. In this case `triggeringActor` will just be the Wall, since we're sending the script message to ourselves, but you could also use "Tell other actor" to trigger `onMessage` on a different actor. We'll explain more about actor types in the next section.

`data` is an optional value (usually a table) that can be sent along with the message. When the message comes from rules, `data` is `nil`. When the message comes from another actor's script via [`actor:sendMessage`](../actor-reference#sendMessage), `data` is whatever value was passed by the sender.

```
-- in the key's script: when colliding with the player, send it our color
function onUpdate(dt)
  local player = castle.closestActorWithTag("player")
  if player and my:isColliding("player") then
    player:sendMessage("pickedUpKey", { color = "red" })
    castle.destroyActor(my)
  end
end
```

```
-- in the player's script: receive the key color
function onMessage(message, triggeringActor, data)
  if message == "pickedUpKey" and data then
    print("Got the " .. data.color .. " key!")
  end
end
```


# Agent-Only API Reference

## Draw API

### `onDraw()`

Called every frame to draw custom graphics for this actor. When `onDraw` is defined, the actor's default drawing/sprite is skipped. Use `castle.draw.*` functions inside this handler — they only work here.

```
function onDraw()
  castle.draw.setColor(1, 0, 0)
  castle.draw.circle("fill", 0, 0, 0.5)
end
```

### Draw functions

These functions can only be called inside the `onDraw()` handler. They draw in the actor's local coordinate space — (0, 0) is the actor's center, and 1 unit = the actor's width/height. The graphics state (color, line width, transforms) is automatically saved before `onDraw()` and restored after, so changes don't leak to other actors. If `onDraw` is defined, the actor's default drawing/sprite is skipped.

#### `castle.draw.setColor(r, g, b, a)` {#drawColor}

Sets the drawing color. `r`, `g`, `b` are floats from 0 to 1. `a` (alpha/opacity) is optional and defaults to 1.

```
castle.draw.setColor(1, 0, 0)       -- red, fully opaque
castle.draw.setColor(0, 0.5, 1, 0.5) -- light blue, half transparent
```

#### `castle.draw.setColorHex(hex, a)` {#drawColorHex}

Sets the drawing color from a hex integer. `a` (alpha/opacity) is optional and defaults to 1.

```
castle.draw.setColorHex(0xFF0000)       -- red
castle.draw.setColorHex(0x0000FF, 0.5)  -- blue, half transparent
```

#### `castle.draw.rectangle(mode, x, y, width, height)` {#drawRectangle}

Draws a rectangle. `mode` is `"fill"` or `"line"`. `x`, `y` is the top-left corner.

```
castle.draw.setColor(1, 0, 0)
castle.draw.rectangle("fill", -0.5, -0.5, 1, 1) -- filled red unit square centered on actor
```

#### `castle.draw.roundedRectangle(mode, x, y, width, height, rx, ry)` {#drawRoundedRectangle}

Draws a rectangle with rounded corners. `rx` and `ry` are the corner radius in x and y.

```
castle.draw.roundedRectangle("fill", -0.5, -0.5, 1, 1, 0.1, 0.1)
```

#### `castle.draw.circle(mode, x, y, radius)` {#drawCircle}

Draws a circle. `mode` is `"fill"` or `"line"`.

```
castle.draw.setColor(0, 1, 0)
castle.draw.circle("fill", 0, 0, 0.5) -- green circle at actor center
```

#### `castle.draw.ellipse(mode, x, y, radiusX, radiusY)` {#drawEllipse}

Draws an ellipse. `radiusX` and `radiusY` are the horizontal and vertical radii.

```
castle.draw.ellipse("fill", 0, 0, 0.5, 0.3)
```

#### `castle.draw.line(x1, y1, x2, y2)` {#drawLine}

Draws a line between two points.

```
castle.draw.setColor(1, 1, 1)
castle.draw.line(-0.5, 0, 0.5, 0) -- horizontal line through actor center
```

#### `castle.draw.polygon(mode, x1, y1, x2, y2, x3, y3, ...)` {#drawPolygon}

Draws a polygon with an arbitrary number of vertices. `mode` is `"fill"` or `"line"`. Requires at least 3 points (6 coordinates). You can also use `table.unpack` to pass vertices from a table.

```
castle.draw.polygon("fill", -0.5, -0.5, 0.5, -0.5, 0, 0.5)

local verts = {-0.3, -0.3, 0.3, -0.3, 0.3, 0.3, -0.3, 0.3}
castle.draw.polygon("line", table.unpack(verts))
```

#### `castle.draw.setLineWidth(width)` {#drawLineWidth}

Sets the line width used by `"line"` mode shapes and `drawLine`.

```
castle.draw.setLineWidth(0.05)
castle.draw.circle("line", 0, 0, 0.5) -- circle outline with custom width
```

#### `castle.draw.push()` {#drawPush}

Saves the current graphics state (color, line width, transform) onto a stack. Use with `drawPop()` to temporarily change state.

#### `castle.draw.pop()` {#drawPop}

Restores the graphics state saved by the last `drawPush()`.

```
castle.draw.setColor(1, 0, 0)
castle.draw.push()
  castle.draw.setColor(0, 0, 1)
  castle.draw.circle("fill", 0, 0, 0.3) -- blue
castle.draw.pop()
castle.draw.circle("fill", 0.5, 0, 0.3) -- red (restored)
```

#### `castle.draw.translate(x, y)` {#drawTranslate}

Translates (moves) the coordinate system by `x`, `y`.

#### `castle.draw.rotate(angle)` {#drawRotate}

Rotates the coordinate system by `angle` in radians.

#### `castle.draw.scale(sx, sy)` {#drawScale}

Scales the coordinate system by `sx`, `sy`.

#### `castle.draw.origin()` {#drawOrigin}

Resets the coordinate transform to the default (actor-local origin).

### Text

#### `castle.draw.text(text, x, y, size [, halign, valign, font])` {#drawText}

Draws text at position `(x, y)`. `size` uses the same units as the Text behavior's fontSize property (default 10, range 1–30; size 10 = 1 world unit tall). Text is drawn in the current color (set with `drawColor`/`drawColorHex`).

Optional parameters:
- `halign`: Horizontal alignment relative to x — `"left"` (default), `"center"`, `"right"`
- `valign`: Vertical alignment relative to y — `"top"` (default), `"middle"`, `"bottom"`
- `font`: Font name — defaults to `"DMSans"`

Available fonts: `DMSans`, `Glacier`, `HelicoCentrica`, `Piazzolla`, `YatraOne`, `Bore`, `Synco`, `Tektur`, `CourierPrime`.

```
function onDraw()
  castle.draw.setColor(1, 1, 1)
  castle.draw.text("Score: 42", -0.4, -0.4, 10)

  -- centered text
  castle.draw.setColor(1, 0.5, 0)
  castle.draw.text("GAME OVER", 0, 0, 20, "center", "middle", "Bore")
end
```

#### `castle.draw.measureText(text, size [, font])` {#measureText}

Returns the width and height of the given text in actor-local units, using the same sizing as `drawText`. Useful for positioning and layout.

```
local w, h = castle.draw.measureText("Hello", 10)
-- draw a background rectangle, then the text on top
castle.draw.setColor(0, 0, 0, 0.5)
castle.draw.rectangle("fill", -w/2, -h/2, w, h)
castle.draw.setColor(1, 1, 1)
castle.draw.text("Hello", 0, 0, 10, "center", "middle")
```


## Leaderboard Scripting

#### `castle.fetchLeaderboardData(config, callback)` {#fetchLeaderboardData}

Fetches leaderboard entries asynchronously so you can read them from script (e.g. to display the top N players, their scores, and usernames, or to feed into [`castle.avatar.setToLeaderboardEntry`](#setToLeaderboardEntry)).

`config` is a table with:
- `variable` (required, string): the variable whose leaderboard to fetch.
- `type` (required, `"high"` or `"low"`): sort direction.
- `scope` (optional, default `"global"`): `"global"`, `"daily"`, `"card"`, or `"custom"`.
- `timezone` (optional, for `"daily"`): `"player"` or `"server"`. Default `"server"`.
- `customScope` (optional, for `"custom"`): the custom scope identifier.
- `cardId` (optional, for `"card"`): override the card id.
- `day` (optional, for `"daily"`): override the day.

The `callback` is called with a data table:
```
{
  list = {
    { place = 1, value = 1000, username = "alice" },
    { place = 2, value = 900, username = "bob" },
    ...
  }
}
```

`fetchLeaderboardData` is rate-limited per scene. If called too often, it returns cached data (if available) or logs a warning.

The fetched data is also cached by scope so `castle.avatar.setToLeaderboardEntry` can reuse it without re-fetching.

```
-- fetch top high scores and show the top 3 usernames
castle.fetchLeaderboardData({ variable = "score", type = "high" }, function(data)
  for i = 1, math.min(3, #data.list) do
    local entry = data.list[i]
    print(entry.place .. ". " .. entry.username .. " — " .. entry.value)
  end
end)
```

### Avatar Methods

These methods change which user's photo an avatar depicts. They are module-level under `castle.avatar` and take the actor as the first argument. Calls on actors whose Drawing2 has no avatar layer log a warning and no-op.

#### `castle.avatar.setToCurrentUser(actor)` {#setToCurrentUser}

Sets the avatar to depict the local player (the user running this device). Works in both editor and play mode.

```
-- when created, show the local player's photo
function onCreate()
  castle.avatar.setToCurrentUser(self)
end
```

#### `castle.avatar.setToOwner(actor)` {#setToOwner}

Sets the avatar to depict the shared owner of this actor (the player whose device controls it in multiplayer). Useful for player tokens where one avatar per player is placed in the scene.

```
-- depict whichever player controls this token
function onCreate()
  castle.avatar.setToOwner(self)
end
```

#### `castle.avatar.setToUser(actor, userId)` {#setToUser}

Sets the avatar to depict a specific user (by session-scoped `userId`) who is currently in the session. If the user isn't in the session, logs a warning and leaves the avatar unchanged.

#### `castle.avatar.setToLeaderboardEntry(actor, config, index)` {#setToLeaderboardEntry}

Sets the avatar to depict the user at a specific rank (`index`, 1-based) in a cached leaderboard. `config` is the same table shape as [`castle.fetchLeaderboardData`](../castle-library-reference#fetchLeaderboardData).

You must call `castle.fetchLeaderboardData` first to populate the cache — `setToLeaderboardEntry` reads the cached result and does not fetch on its own. If the cache is missing or the index is out of range, the avatar is left unchanged.

```
-- show the avatars of the top 3 high-score players on three avatar actors tagged
-- "podium-1", "podium-2", "podium-3"
castle.fetchLeaderboardData({ variable = "score", type = "high" }, function(data)
  for i = 1, 3 do
    local a = castle.actorsWithTag("podium-" .. i)[1]
    if a then
      castle.avatar.setToLeaderboardEntry(a, { variable = "score", type = "high" }, i)
    end
  end
end)
```

#### `castle.avatar.getUser(actor)` {#getUser}

Returns a table `{ username, userId, isActive }` for the user this avatar currently depicts, or `nil` if there is no depicted user (or the user is not available in the session). The `userId` is session-scoped and should not be treated as a stable identifier outside of the current session.

```
-- print the username of whoever this avatar depicts
local user = castle.avatar.getUser(self)
if user then
  print("Avatar shows: " .. user.username)
end
```

## Analytics (Agent)

<!-- NOTE: This section intentionally differs from castle-docs/docs/scripts/castle-library-reference.md.
     The docs tell users to copy event type IDs from the Analytics tab, but the agent already has
     the IDs injected into its context (see "Custom analytics event types" in AgentSheet.js buildPayload).
     Without this change the agent tells users to look up IDs manually instead of using them directly. -->

#### `castle.logAnalyticsRecord(id, intProperty1?, ..., intProperty5?)` {#logAnalyticsRecord}

Logs a record analytics event. `id` is the numeric eventTypeId of a record-type event. The available event types, their IDs, and their property names are listed in the "Custom analytics event types" section of the context. Use those IDs directly. The integer property arguments are optional and correspond to the named properties defined on the event type, in order. At most 10 record events can be logged per deck play.

```
-- use the eventTypeId from the context, e.g. for a record event named "Level Finished" with id 1482
castle.logAnalyticsRecord(1482, currentLevel, score, elapsedTime)
```

#### `castle.logAnalyticsCounter(id)` {#logAnalyticsCounter}

Increments a counter analytics event. `id` is the numeric eventTypeId of a counter-type event. Counter totals are logged once at the end of each deck play. Up to 100 distinct counter types per deck play.

```
-- increment a counter event, e.g. for a counter event named "Coins Collected" with id 1097
castle.logAnalyticsCounter(1097)
```


# Math Library Reference

## Rounding Functions

#### `math.round(number)` {#round}

Rounds to the nearest integer.

```
-- returns 1
math.round(1.1)

-- returns 2
math.round(1.9)
```

#### `math.floor(number)` {#floor}

Rounds down to the nearest integer.

```
-- returns 1
math.round(1.1)

-- returns 1
math.round(1.9)
```

#### `math.ceil(number)` {#ceil}

Rounds up to the nearest integer.

```
-- returns 2
math.round(1.1)

-- returns 2
math.round(1.9)
```


## Trigonometry Functions

### Conversion

The Lua math library uses radians. Some parts of the Castle library use degrees. For example,  
[layout.rotation](./actor-reference#layout.rotation) is in degrees. If you want to use [math.sin](#sin) on [layout.rotation](./actor-reference#layout.rotation), you'll need to convert it to radians first:
```
local myRotationDegrees = my.layout.rotation
local myRotationRadians = math.rad(myRotationDegrees)
math.sin(myRotationRadians)
```

#### `math.rad(angle in degrees)` {#rad}

Converts from degrees to radians

#### `math.deg(angle in radians)` {#deg}

Converts from radians to degrees

### Common

These are the trigonometry function most commonly used in games.

#### `math.cos(angle in radians)` {#cos}

`math.cos` is commonly used to get the X component of an angle.

Let's say you want to draw something 45 degrees up and 2 units away from the current actor. Here's how you'd get the X position for that:

```
local myXPosition = my.layout.x
local angleInRadians = math.rad(45)

-- math.cos(angle) will return the X position 1 unit away,
-- so we need to multiply by 2.0 to get the result 2 units away
local dx = math.cos(angleInRadians) * 2.0

local x = myXPosition + dx
```

#### `math.sin(angle in radians)` {#sin}

`math.sin` is commonly used to get the Y component of an angle.

Let's say you want to draw something 45 degrees up and 2 units away from the current actor. Here's how you'd get the Y position for that:

```
local myYPosition = my.layout.y
local angleInRadians = math.rad(45)

-- math.sin(angle) will return the Y position 1 unit away,
-- so we need to multiply by 2.0 to get the result 2 units away
local dy = math.sin(angleInRadians) * 2.0

local x = myYPosition + dy
```

#### `math.atan2(y, x)` {#atan2}

`math.atan2` is used to convert x and y coordinates to an angle. Here's an example of using it to get the angle between you and another actor:

```
local otherActor = castle.closestActorWithTag("wall")

// The distance in the X direction from my actor to otherActor
local dx = otherActor.layout.x - my.layout.x
// The distance in the Y direction from my actor to otherActor
local dy = otherActor.layout.y - my.layout.y

// This returns the angle from my actor to otherActor
math.atan2(dy, dx)

```

### Other

#### `math.tan(angle in radians)` {#tan}


#### `math.acos(number)` {#acos}

#### `math.asin(number)` {#asin}

#### `math.atan(number)` {#atan}

This is similar to [math.atan2](#atan2) but only takes a single number. It's usually better to just use [math.atan2](#atan2) instead of this.

#### `math.cosh(number)` {#cosh}

#### `math.sinh(number)` {#sinh}

#### `math.tanh(number)` {#tanh}


## Randomness Functions

#### `math.random(...)` {#random}

`math.random` has a few different formats:

- `math.random()` - Returns a random number between 0 and 1.

- `math.random(number)` - Returns a random number between 1 and the number you pass in. The number is converted to an integer, so if you pass in 3.5, you'll get a number between 1 and 3.

- `math.random(min number, max number)` - Returns a random number between min number and max number. Both numbers are converted to integers, so if you pass in (1.5, 6.2), you'll get a number between 1 and 6.

#### `math.randomseed(number)` {#randomseed}

Sets the random seed. When you call `math.random` normally, it will return a different number every time you run your deck. If you call `math.randomseed` with a fixed number, every `math.random` call after that will be the same every time you run your deck. Here's an example:

```
math.randomseed(0)

-- This will return 0.55145569... every time you run the deck
math.random()
```

This function is useful to help debug your code. It can also be useful if you want to record and replay some events without randomness. You don't need to use it if you want `math.random` to actually be random.

#### `math.choose(a, b)` {#choose}

Returns one of `a` or `b`, each with `0.5` probability.

#### `math.weightedChoose(a, b, aWeight, bWeight)` {#weightedChoose}

Returns one of `a` or `b`, weighted by their respective weights `aWeight` and `bWeight`. The probability of `a` being returned is `aWeight / (aWeight + bWeight)`.

#### `math.gauss(mean, sigma)` {#gauss}

Returns a random number with a Gaussian distribution.


## Misc Functions

#### `math.max(multiple numbers)` {#max}

Returns the largest number.

```
-- Returns 3

math.max(1, 2, 3)
```

#### `math.min(multiple numbers)` {#min}

Returns the smallest number.

```
-- Returns 1

math.max(1, 2, 3)
```

#### `math.abs(number)` {#abs}

Returns the absolute value.

```
-- Returns 9

math.abs(-9)
```

#### `math.clamp(number, min number, max number)` {#clamp}

Changes the number to be between the min and max numbers.

```
-- 2 is already between 1 and 3, so this returns 2
math.clamp(2, 1, 3)

-- 0 is below 1, so returns 1
math.clamp(0, 1, 3)

-- 4 is above 3, so returns 3
math.clamp(4, 1, 3)
```

#### `math.mix(a, b, mix)` {#mix}

Returns a value partway from `a` to `b`, depending on the `mix` parameter. A `mix` of `0` gives `a`, while a `mix` of `1` gives `b`. A `mix` of `0.5` gives a value exactly halfway between `a` and `b`. The result is computed as `(1 - mix) * a + mix * b`.

#### `math.sign(number)` {#sign}

Returns just the sign of the number.

- If the number is negative, it returns -1
- If the number is positive, it returns 1
- If the number is 0, it returns 0

#### `math.pow(number x, number y)` {#pow}

Returns x<sup>y</sup>.

#### `math.sqrt(number)` {#sqrt}

Returns the square root.

Be careful! If the number is negative this will return `NaN`, which stands for `Not a Number`.

#### `math.noise(number x, number y, number z)` {#noise}

Returns 3d perlin noise for the point (x, y, z). Returns a number between -1 and 1.

#### `math.perlin(number x, number y, number z)` {#perlin}

Same as `math.noise`.

#### `math.fmod` {#fmod}

#### `math.exp(number)` {#exp}

#### `math.log` {#log}

#### `math.log10` {#log10}

#### `math.modf` {#modf}

#### `math.frexp` {#frexp}

#### `math.ldexp` {#ldexp}
# String Library Reference

### Operators

#### `..` {#..}

Combines two strings.

```
local s = "hello" .. " castle"

-- now s is the string "hello castle"
```

#### `#` {##}

Returns the length of the string. Same as [`string.len`](#len).

```
local s = "hello"
local n = #s

-- n is the number 5
```

### Functions

#### `string.len(string)` {#len}

Returns the length of the string. Same as [`#`](##).

#### `string.split(string, separator)` {#split}

Splits the first string using the second string and returns each

#### `string.sub(string, number from, number to)` {#sub}

Returns a substring of the string. Use this to get only a part of the string.

```
-- returns the string "st"
string.sub("castle", 3, 4)
```

If you only use 2 arguments, it will return the entire end of the string.

```
-- returns the string "stle"
string.sub("castle", 3)
```

#### `string.lower(string)` {#lower}

Returns the string with every character converted to lower case.

#### `string.upper(string)` {#upper}

Returns the string with every character converted to upper case.

#### `string.reverse(string)` {#reverse}

Returns the reversed string.

```
-- returns "cba"
string.reverse("abc")
```

#### `string.rep(string, number of repeats)` {#rep}

Returns the string repeated a number of times.

```
-- returns the string "hihihi"
string.rep("hi", 3)
```

#### `string.find(string to search, string to search for)` {#find}

Searches the first string for the second string. If it finds the second string, it returns the position of the second string in the first string. If it doesn't find the second string, it returns `nil`.

```
-- This will return 17 since there are 17 characters before "string"
string.find("hello this is a string", "string")

-- This will return nil
string.find("hello this is a string", "castle")
```

Note: The second argument is actually a [string pattern](https://www.lua.org/manual/5.3/manual.html#6.4.1).

#### `string.format(format string, arguments...)` {#format}

Formats the first argument using the remaining arguments and returns that string.

You can do something similar by using `..` to combine strings. This function just makes it easier in some cases.

You can use a few special character in the format string:

- `%i` - This will print an integer.
- `%f` - This will print a float.
- `%s` - This will print a string.

```
-- This will return the string "hello! 1 1.000000 castle"
string.format("hello! %i %f %s", 1, 1, "castle")
```

You can also specify the precision by adding a `.` and then a number

```
-- This returns 1.234000
string.format("%f", 1.234)

-- This returns 1.23
string.format("%.2f", 1.234)
```

#### `string.gsub(string, string to search for, string to replace with)` {#gsub}

Runs a find and replace on the first string and returns the result.

```
-- This returns the string "test string: castle castle castle"
string.gsub("test string: hi hi hi", "hi", "castle")
```

Note: The second argument is actually a [string pattern](https://www.lua.org/manual/5.3/manual.html#6.4.1).

#### `string.match(string, pattern)` {#match}

Looks for the [pattern](https://www.lua.org/manual/5.3/manual.html#6.4.1) in the string. If it finds the pattern, it returns matches from the pattern. If it doesn't find the pattern, it returns `nil`.

```
-- Returns the string "123"
string.match("hello 123 hello", "%d%d%d")
```

#### `string.gmatch(string, pattern)` {#gmatch}

Returns an [iterator](https://www.lua.org/pil/7.1.html) function that returns the next capture from the [pattern](https://www.lua.org/manual/5.3/manual.html#6.4.1) each time it is called. 

```
-- This will print "hi" "this" "is" "castle" each on a separate line
local s = "hi this is castle"
for w in string.gmatch(s, "%a+") do
  print(w)
end
```

#### `string.byte(string)` {#byte}

Returns a number representing the first character of the string.

The opposite of [`string.char`](#char).

```
-- Returns 97
string.byte("abc")
```

You can also use a second argument to choose which character of the string is used.

```
-- Returns 98
string.byte("abc", 2)
```


#### `string.char(one or more numbers)` {#char}

Converts each of the numbers into a character and then combines them and returns that string.

The opposite of [`string.byte`](#byte).

```
-- Returns the string "abc"
string.char(97, 98, 99)
```
