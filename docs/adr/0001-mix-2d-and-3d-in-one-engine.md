# Mix 2D and 3D in one engine

A Game may need a 3D world and a 2D inventory in the same frame. Keep one engine lifecycle and allow distinct 2D and 3D components in the same Scene and ECS, avoiding a global dimension switch. Preserve existing 2D APIs, defaults and behavior so Games such as Heaven-Hell can upgrade without a migration.
