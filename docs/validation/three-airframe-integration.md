# Three-airframe DayZ integration plan

Start at LFHeli main `34b4806`. The candidate fleet is OH-1 (first: recon and FLIR display), HH-60G (second: cockpit and flight integration), and Gaviota B-07 (third: homemade pack). These are in-game validation tasks only. No ship or deploy decision is implied by a plan or by successful packaging.

## Work in parallel without overlapping existing drafts

| Proposed slice | Scope | Acceptance |
| --- | --- | --- |
| Current PRs #3–5 | Keep exact AutoHover projection, seat scan and HUD changes with their existing owners | One isolated run per compatible repo batch; verify the relevant behavior, not just package load. Report each PR independently. |
| OH-1 cosmetics | Markings, exterior paint and material coverage only; follow the affected face through UV, material and texture before changing anything | Side-by-side before/after in DayZ under the same lighting, left/right, near and across relevant LODs. No reversed text, stretched patches, missing selections, or seams exposed by moving panels. |
| OH-1 FLIR display | Reproduce reported camera/widget state failures before editing. Fence changes from shared HUD and seat scan code | Enter, cycle available display modes, exit, re-enter and change seats. Verify normal camera, post-processing, controls and overlays return without new script errors. |
| HH-60G | Complete the game-side flight and cockpit wiring without sharing changes with a paint or HUD fix | Verify authorized source asset and its license, exactly matching package hashes, pilot seat/control/cockpit behavior, and the same basic flight checklist. Do not copy meshes from a restricted source into this repository. |
| Gaviota B-07 | Own addon with LFHeliCore dependency; appearance revisions are separate from class/seat/animation wiring | Right generator and battery appearance via verified vanilla model references, chassis matched to the vanilla blue-barrel reference, Nexo N at nose and tail while retaining B-07. Confirm a normal generator outside the addon remains unaffected if any shared behavior changes. |
| Shared basic flight | Work on one observed failure at a time; don't alter shared flight or HUD files while #3–5 conflict | Baseline and candidate under identical controls and conditions, then repeat applicable checks on all three. No speculative parameter changes from a package-only smoke test. |

## Isolated test gate

- Record candidate commit, exact packaged input and SHA-256, engine build, mission/run ID and the selected aircraft and loaded mod paths. Hash the files actually selected for the test; record what the log can and cannot attribute. A PBO load line is not a mission marker.
- Verify pilot entry/exit, neutral and released inputs, takeoff, controllable hover, landing and re-entry. Keep ordinary ground contact, game input focus changes and relevant role transitions in the matrix. Mark the tests and results independently; don't claim runtime evidence from a static or synthetic check.
- Keep screenshots for cosmetics and FLIR separately. A render can help localize a defect but cannot prove material choice or orientation in DayZ.
- Use the shared testing queue, a disposable profile and a matched package set. Grade each case PASS, FAIL, or INCONCLUSIVE. An early exit, conflicting session, missing model or absent mission marker is not a pass. Review the exact PR head with its evidence before normal merge. Do not treat isolated tests as a production deployment.

## Before booking a native test slot

- **OH-1 display and HUD:** The cockpit display is unavailable in a serverless
  session. Record this case as not exercised rather than failed or passed.
  Test display and normal HUD restoration only with an already-isolated
  matched DayZ server and client and the recorded candidate package hashes.
- **OH-1 paint:** If a trusted source shows a cosmetic marking with a known
  side, match that side first. Then compare both sides, moving panels and
  distance under matching light. The [paint baseline](oh1-paint-baseline.md)
  shows the three albedo aliases in use are byte-identical; it does not
  establish whether a model or its UVs are mirrored.
- **Gaviota B-07:** Build the candidate addon with the current base core,
  separately from the Core-only batch. Confirm the model was binarized and
  record both loaded PBO hashes. Start from the bare airframe and fit the
  parts manually; a debug spawn, an older bundle or approval to test is
  not a substitute for that result.
