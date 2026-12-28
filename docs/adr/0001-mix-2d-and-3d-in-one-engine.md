# Mix 2D and 3D in one engine

A Game may need a 3D world and a 2D inventory in the same frame. Keep one engine lifecycle and allow distinct 2D and 3D components in the same Scene and ECS, avoiding a global dimension switch. Preserve existing 2D APIs, defaults and behavior so Games such as Heaven-Hell can upgrade without a migration, except for the solid contact change below.

## Exception for 2D solid contacts

[Heaven-Hell #25](https://github.com/abbecool/Heaven-Hell/issues/25) lets each Game choose its collision response. Automatic resolution used to move bodies and remove inward velocity before a Game could observe the contact. Existing callbacks still compile, but Games that relied on that behavior must [resolve solids explicitly](../../README.md#upgrading-2d-contact-handlers).
