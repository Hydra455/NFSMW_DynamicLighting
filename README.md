# NFSMW - Dynamic Lighting

## Dynamic Lighting is a graphics modification for Need for Speed: Most Wanted (2005) that introduces a fully dynamic lighting system and expands the game's original timecycle system, bringing a new atmosphere to Rockport while keeping the identity of the original game.

## The city comes alive at night with illuminated streets, buildings, tunnels, billboards, stadiums and other locations throughout the map. Every time of day has its own atmosphere, environmental lighting, color grading and vehicle reflections.

## Dynamic Lighting
- Over 13,500 light sources placed throughout Rockport.
- Dynamic lighting affecting the environment, vehicles and scenery.
- Custom light flares with adjustable colors, sizes and intensity.
- Illuminated streetlights, tunnels, parking lots, gas stations and stadiums.
- Destructible streetlights that stop emitting light when destroyed.
- Smooth linear light fading based on distance.
## Timecycle System
- Dynamic day and night cycle based on in-game time.
- Morning, afternoon, night and late-night timecycles.
- Improved Sunny, Overcast, Dusk Sunny and Dusk Overcast presets.
- Support for additional custom timecycles.
- Smooth transitions between different times of day.
- Individual VisualLook, ambient, diffuse, specular, sky and fog settings.
## Vehicle Lighting
- Dynamic headlights for player and traffic vehicles.
- Headlight, taillight, brake light and reverse light flares.
- Police siren flares and colored dynamic lighting.
- Timecycle-dependent vehicle materials and reflections.
- Frontend garage lighting synchronized with gameplay time.
## Night Atmosphere
- Carbon-inspired blue nighttime atmosphere.
- Custom moon with directional and ambient illumination.
- Illuminated building windows and storefronts.
- Emissive billboards, neon signs and decorative objects.
- Colored lighting from illuminated scenery.
- Light reflections on dry and wet road surfaces.
- Sun visibility adjusted according to the time of day.
## Performance
- Optimized spatial light selection.
- Batched flare rendering.
- Distance-based light culling.
- Configurable rendering budgets.
- Shared lighting passes to reduce unnecessary draw calls.
## Customization
- Editable INI configuration files.
- Individual lighting settings for different areas of Rockport.
- Adjustable light colors, radius, intensity and flare size.
- Fully customizable timecycles and VisualLook parameters.
- Configurable moon, vehicle lighting and frontend lighting.

# Xbox 360 Compatibility Update - Patch Fix v1.2

This update introduces compatibility with the Xbox 360 Stuff Pack, allowing the Dynamic Lighting mod to work alongside its improved shaders, textures, materials and environment effects.

### Added

- Automatic detection of the Xbox 360 Stuff Pack.
- Support for Xbox 360 world, vehicle, vegetation and terrain shaders.
- Dynamic lighting support for Xbox 360 grass.
- Per-pixel grass illumination from streetlights and vehicle headlights.
- Streetlight illumination on player, traffic, police and AI vehicles.
- Vehicle-to-vehicle headlight illumination.
- Xbox 360-specific lighting and material adjustments.
- Separate grass, vehicle, headlight and environment lighting intensity settings.
- Compatibility with the existing Xbox 360 visual treatment and HDR effects.

### Fixed

- Environment shadows remaining visible during nighttime.
- Player and traffic headlights not illuminating other vehicles.
- Streetlights not illuminating vehicle surfaces.
- Dynamic lighting not affecting grass.
- Overexposed grass near light sources.
- Excessive lighting from overlapping light sources.
- Abrupt lighting transitions between grass patches.
- Incorrect shader transformations and material responses.
- Sun visibility during nighttime.
- Rendering compatibility with Xbox 360 shaders.

### Removed

- Unwanted daytime shadows during nighttime.
- Artificial brightness applied to dark grass textures.
- Excessive grass lighting accumulation.
- Unnecessary additional grass rendering passes.

### Improved

- Nighttime color balance.
- Streetlight and headlight intensity.
- Grass lighting falloff to better match road surfaces.
- Vehicle diffuse and specular lighting.
- Rendering stability and light selection.
- Compatibility with the original PC version.
