run(function()
   local descriptions = wl.Descriptions()

   -- A building name instead of an enhancement table must raise a Lua error
   -- instead of crashing.
   local ok, err = pcall(function()
      descriptions:modify_unit("building", "barbarians_quarry", "enhancement", "barbarians_lumberjacks_hut")
   end)
   assert_false(ok)
   print("Got expected error: " .. tostring(err))

   -- The documented table form works.
   descriptions:modify_unit("building", "barbarians_quarry", "enhancement", {
      name = "barbarians_lumberjacks_hut",
      enhancement_cost = { log = 1 },
      enhancement_return_on_dismantle = {},
   })
   assert_equal("barbarians_lumberjacks_hut",
      wl.Game():get_building_description("barbarians_quarry").enhancement.name)

   print("# All Tests passed.")
   wl.ui.MapView():close()
end)
