# Hey, you. Yes, you with the 40 selected actors.

Let's talk about a tiny thing that quietly ruins your afternoon.

## The moment

You've got a row of pillars. Or lamps. Or trees you scattered "randomly". You select them all because you want
to lift every one of them up by 50 units. Easy, right?

You open **Details → Transform**, click the Z box, and... it says **Multiple Values**.

Of course it does. They're all at different heights. That's the whole point of the scatter.

So you type `+50` the way you would on a single actor, because Unreal lets you do maths in those boxes and you
love that about it. You press Enter.

And now every pillar sits at exactly `0`. Or `+50` got ignored. Or you got the number `50` stamped on all 40 of
them, and your carefully hand-placed row is now a flat line. Hello, Ctrl+Z. Hello, "okay, I'll just do them one
at a time."

Forty actors. Three axes. You see where this is going.

Here's what that looks like in the editor. Two actors selected, and the boxes just shrug:

![Two actors selected: the Transform fields show Multiple Values](images/multiple-values.png)

## Why it happens (it's not you)

When values differ, the box has no single number to do maths *on*. "Multiple Values" isn't a number, so Unreal
shrugs and treats whatever you type as the **new value for everyone**. Arithmetic needs a starting point, and
the box doesn't have one. It's a fair rule. It's just not what you meant.

What you meant was: *"take each one's own value and add 50 to it."*

## What this plugin does

It teaches the box to hear what you meant.

Select your 40 actors. Type `+50` in Z. Press Enter. Each pillar goes up by 50 **from wherever it was standing**.
The tall one stays taller. The short one stays shorter. Your row keeps its personality.

![Before and after: the same +50 with and without the plugin](images/before-after.svg)

Same box, same `+100`, just typed in and ready to go:

![Typing +100 into the Location X field](images/typing-operator.png)

That's it. That's the whole trick. The same goes for the rest of the operators:

![Operator cheat sheet with two actors](images/operators.svg)

| You type | Every actor does this to *its own* value |
|----------|------------------------------------------|
| `+100`   | adds 100 |
| `-5`     | takes away 5 |
| `*2`     | doubles |
| `/4`     | quarters |
| `%360`   | wraps around (great for tidying rotations) |
| `50`     | just sets it to 50, like always |

And you can get fancy: `+2*3` adds 6. The box does the maths before the plugin even sees it.

## "But will it feel weird?"

Nope, and that was the point. The Transform section looks like the one you already know: the red/green/blue axis
strips, the little reset arrows, the Relative/World dropdown, the scale lock, even the Mobility buttons. You
won't be learning a new panel. You'll just notice one day that the thing you always wished worked... works.

![The Transform section for one actor, looking like stock Unreal](images/transform-panel.png)

And here's the quick tour of what happens behind the curtain when you press Enter:

![What happens when you press Enter](images/how-it-works.svg)

Single actor selected? Behaves exactly as before. Everything the same value? Same as before. The plugin only
steps in when your boxes say "Multiple Values", which is exactly the moment you needed help.

## Oops-proofing

- **One Ctrl+Z.** Fix 40 actors, undo 40 actors, in one step. (Unreal counts selection clicks as their own
  undo steps, so if you clicked around afterwards, hit undo a couple more times.)
- **Divide by zero?** Politely refused. A warning in the log, nothing changes, nobody explodes.
- **Don't like it?** Type `TransformMath.ReplaceNativeTransform 0` in the console and the stock panel comes
  right back. No hard feelings.

## A few honest notes

I'd rather tell you now than have you find out later:

- Rotation maths is done on the plain Roll / Pitch / Yaw numbers in the boxes, just like typing maths into a stock rotation field. `+10` adds 10 to that number. It is not a "rotate by 10 degrees" tool, so multiplying several axes at once can surprise you. That is by design.
- The Mobility buttons always offer all three choices, while stock Unreal hides some for certain actor types.
- It's built and tested on Unreal Engine 5.8 on Windows. Other versions might work. I just can't promise.

## Try it in 30 seconds

1. Drop the `TransformMath` folder into your project's `Plugins` folder and enable it.
2. Select a bunch of messy, differently-placed actors.
3. Type `+10` in any Transform box. Press Enter.
4. Watch every one of them move from where *it* was. Smile a little.

Go on, nudge something. 💛
