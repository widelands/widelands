push_textdomain("tribes")

local dirname = path.dirname (__file__)

wl.Descriptions():new_productionsite_type {
   name = "frisians_reindeer_farm",
   -- TRANSLATORS: This is a building name used in lists of buildings
   descname = pgettext ("frisians_building", "Reindeer Farm"),
   animation_directory = dirname,
   icon = dirname .. "menu.png",
   size = "big",

   buildcost = {
      brick = 1,
      granite = 2,
      log = 2,
      reed = 2
   },
   return_on_dismantle = {
      brick = 1,
      granite = 1,
      log = 1,
      reed = 1
   },

   baked_animations = {
      build = {
         atlas = "reindeer_farm",
         frames = 4,
         hotspot = { 84, 61 }
      },
      idle = {
         atlas = "reindeer_farm",
         frames = 20,
         fps = 10,
         hotspot = { 84, 81 }
      },
      working = {
         atlas = "reindeer_farm",
         frames = 20,
         fps = 10,
         hotspot = { 84, 81 }
      },
      unoccupied = {
         atlas = "reindeer_farm",
         frames = 1,
         hotspot = { 84, 61 }
      },
   },

   aihints = {
      prohibited_till = 1200
   },

   working_positions = {
      frisians_reindeer_breeder = 1
   },

   inputs = {
      { name = "barley", amount = 8 },
      { name = "water", amount = 8 }
   },

   programs = {
      main = {
         -- TRANSLATORS: Completed/Skipped/Did not start working because ...
         descname = _("working"),
         actions = {
            -- time total: 30 + 38.6 + 30 + 38.6 + 30 + 42.2 = 209.4 sec
            "call=recruit_deer",
            "call=make_fur",
            "call=recruit_deer",
            "call=make_fur",
            "call=recruit_deer",
            "call=make_fur_meat",
         }
      },
      recruit_deer = {
         -- TRANSLATORS: Completed/Skipped/Did not start rearing reindeer because ...
         descname = pgettext("frisians_building", "rearing reindeer"),
         actions = {
            -- time: 15 + 15 = 30 sec
            "return=skipped unless economy needs frisians_reindeer",
            "consume=barley water",
            "sleep=duration:15s",
            "animate=working duration:15s",
            "recruit=frisians_reindeer"
         }
      },
      make_fur = {
         -- TRANSLATORS: Completed/Skipped/Did not start producing fur because ...
         descname = pgettext("frisians_building", "producing fur"),
         actions = {
            -- time: 15 + 20 + 3.6 = 38.6 sec
            "return=skipped unless economy needs fur",
            "consume=barley water",
            "sleep=duration:15s",
            "animate=working duration:20s",
            "produce=fur"
         }
      },
      make_fur_meat = {
         -- TRANSLATORS: Completed/Skipped/Did not start producing fur because ...
         descname = pgettext("frisians_building", "producing fur"),
         actions = {
            -- time: 15 + 20 + 2 * 3.6 = 42.2 sec
            "return=skipped unless economy needs fur",
            "consume=barley water",
            "sleep=duration:15s",
            "animate=working duration:20s",
            "produce=fur meat"
         }
      },
   },
}

pop_textdomain()
