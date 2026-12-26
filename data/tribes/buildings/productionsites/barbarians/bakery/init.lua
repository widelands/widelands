push_textdomain("tribes")

local dirname = path.dirname(__file__)

wl.Descriptions():new_productionsite_type {
   name = "barbarians_bakery",
   -- TRANSLATORS: This is a building name used in lists of buildings
   descname = pgettext("barbarians_building", "Bakery"),
   icon = dirname .. "menu.png",
   size = "medium",

   buildcost = {
      log = 2,
      blackwood = 2,
      granite = 2,
      reed = 2
   },
   return_on_dismantle = {
      log = 1,
      blackwood = 1,
      granite = 2
   },

   animation_directory = dirname,
   baked_animations = {
      idle = { atlas = "bakery", frames = 1, hotspot = { 48, 70 } },
      unoccupied = { atlas = "bakery", frames = 1, hotspot = { 48, 70 } },
      working = { atlas = "bakery", fps = 6, frames = 60, hotspot = { 48, 70 } },
      build = { atlas = "bakery", frames = 4, hotspot = { 48, 70 } },
   },

   aihints = {
      prohibited_till = 500
   },

   working_positions = {
      barbarians_baker = 1
   },

   inputs = {
      { name = "water", amount = 6 },
      { name = "wheat", amount = 6 }
   },

   programs = {
      main = {
         -- TRANSLATORS: Completed/Skipped/Did not start baking bread because ...
         descname = pgettext("barbarians_building", "baking pitta bread"),
         actions = {
            -- time total: 20.8 + 2 * (20 + 3.6) = 68 sec
            "return=skipped unless economy needs barbarians_bread",
            "consume=water:3 wheat:3",
            "sleep=duration:20s800ms",
            "animate=working duration:20s",
            "produce=barbarians_bread",
            "animate=working duration:20s",
            "produce=barbarians_bread"
         }
      },
   },
}

pop_textdomain()
