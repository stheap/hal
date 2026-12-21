# Expression editor notes (from the decompiled app bundle, screenshots 2026-12-21)

## UI seen in the app (Android)
- Param that takes an expression: bottom sheet "MODIFY <PARAM>" with a "Wrap in expression" button and "Set to: [type]" chip. Tapping the chip opens "CHOOSE EXPRESSION TYPE" (sections: Values, Choices, Randomness, Spatial relationships, Arithmetic, ... recently used types float to the top).
- Each operand is a card ("Numerator", "Denominator"): a flask icon button opens a nested "MODIFY NESTED EXPRESSION" sheet (stacked over the parent, own Done); leaf constants show inline as number input with - / + steppers; a nested expression shows as readable text e.g. sin(((clock * 3) + My own: Layout: X Position)). Up/down arrows button between operands swaps them.
- Example from screenshots: Velocity Y = divide( sin( (time*3) + behavior property[self, Layout X position] ), constant 4 ).
- Type names in the picker are friendly ("divide", "a constant number", "The value of a variable"); JSON expressionType is the short key below.

## expressionType keys by picker category (bundle order)
- **values**: number, variable, ticker, behavior property, art frames
- **functions**: repeats finished, abs, floor, round, mix, clamp, number of actors, sqrt, smooth, number of players in session
- **arithmetic**: +, *, -, /, %, ^, log
- **spatial relationships**: actor distance, actor angle, angle of motion, speed, touch x, touch y, face feature, face feature size
- **trigonometry**: atan, acos, asin, tan, cos, sin, rad
- **time & date**: time, beats elapsed, current beat in bar, current bar, time since last beat, clock tempo, current date
- **music**: note played
- **choices**: min, max, choose, weighted choose
- **randomness**: random, perlin, gauss
- **sensors**: device tilt x, device tilt y
- **player stats**: days played, days since first play, days since last play, days played streak, play count
- **players**: controlling player id, current player id

## Params: verified vs unknown
- VERIFIED from saved decks: `number` {value}; `variable` {variableId}; `random` {min,max,discrete}; `behavior property` {actorRef:{kind,tag},behaviorId,propertyName}; binary ops (+ - * / % ^) {lhs,rhs}.
- Lua signatures from the bundled docs (param names in JSON NOT found; likely positional/guesses): choose(a,b); weightedChoose(a,b,aWeight,bWeight); gauss(mean,sigma); clamp(n,min,max); mix(a,b,mix); min/max(multiple); abs(n); perlin(x,y).
- The engine (castle-core.wasm) de-duplicates strings, so param names are not recoverable from it. To get them: save a deck from the app using each type, then scan the saved JSON (script: ~/castle-re/scan.py).

## Editor status
- hal editor (src/page/rules.js) still edits expression-valued params as raw JSON; display via ex() in core.js and expression() in src/core/rules.cpp.
## Built 2026-12-21 (src/page/rules.js, section "expression editor")
- Tapping the flask/expression button on any expression-valued param opens the nested sheet editor (view `ex`): Wrap in expression, "Set to: [type]" chip -> category picker (view `xt`, recents first), operand cards with number box and -/+, flask to nest, swap arrows for binary ops, "Edit as JSON" fallback per node. Edits apply live and go through commit() so undo/redo work.
- Param names in XS are VERIFIED only for number, variable, random, behavior property and + - * / % ^ (lhs/rhs). Everything else (choose a/b, weighted choose aWeight/bWeight, gauss mean/sigma, clamp value/min/max, mix a/b/mix, smooth, log base/value, unary `value`, perlin x/y) is a GUESS; existing keys in a saved deck are kept and shown as-is. Check against decks saved from the real app.
- Not exercised in a browser yet. Backups: rules.js.bak-preexpr, core.js.bak-preexpr, ~/castle-re/hal.installed-before-expr.bak.

## hal udev (2026-12-21)
Operations taken from the app bundle (extract with ~/castle-re/g3.py -> g3small.txt). Field sets verified live with read-only queries; mutations checked by validation errors only.
- home = paginateFeed(feedId: "for_you"); rows = exploreFeeds(apiVersion: 13, hubPanelSpecVersion: 2, ...); paginateFeed returns [Deck].
- deck reactions: toggleReaction(deckId, reactionId, enabled) -> [Reaction{reactionId count isCurrentUserToggled}] (not in the bundle, found via "Did you mean" validation errors).
