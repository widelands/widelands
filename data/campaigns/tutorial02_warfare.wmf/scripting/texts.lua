-- =======================================================================
--                      Texts for the tutorial mission
-- =======================================================================

-- We want the soldier here so we can get some actual stats.
local tribe = wl.Game():get_tribe_description("barbarians")
local soldier = wl.Game():get_worker_description(tribe.soldier)

local empire_tribe = wl.Game():get_tribe_description("empire")
local empire_soldier = wl.Game():get_worker_description(empire_tribe.soldier)

function h2_image(imagepath, text)
   return h2(img(imagepath) .. space() .. text)
end

-- =============
-- Texts below
-- =============

introduction = {
   title = _("Introduction"),
   body = (
      h1(_("Soldiers, Training and Warfare")) ..
      p(_([[In this scenario, I’m going to tell you about soldiers, their training and their profession: warfare. Although Widelands is about building up, not burning down, there is an enemy you sometimes have to defeat. Yet warfare is mainly focused on economics, not on military strategies, and its mechanics deserve explanation.]])) ..
      p(_([[I’ve set up a small village that contains the most important buildings. You also have enough wares, so you do not have to take care of your weapons production. In a real game, you will not have this luxury.]]))
   ),
   h = messagebox_h_step(-2)
}

abilities = {
   position = "topright",
   title = _("Soldiers’ abilities"),
   body = (
      p(_([[New soldiers are created differently from normal workers: recruits will walk from a warehouse (or your headquarters) to the barracks where they will receive some basic training and become soldiers. Basic Barbarian soldiers do not use armor, they only need an ax.]])) ..
      p(_([[Take a look at the soldiers that are on their way to our military buildings. They look different from normal workers: they have a health bar over their head that displays their remaining health, and they have four symbols, which symbolize the individual soldier’s current levels in the four different categories: health, attack, defense and evade.]])) ..
      -- TRANSLATORS: the current stats are: 3 health, 5 attack, 0 defense, 2 evade.
      p((_([[If a Barbarian soldier is fully trained, he has level %1% health, level %2% attack, level %3% defense and level %4% evade. This is one fearsome warrior then! The individual abilities have the following meaning:]])):bformat(soldier.max_health_level, soldier.max_attack_level, soldier.max_defense_level, soldier.max_evade_level)) ..
      h2_image("tribes/workers/barbarians/soldier/health_level0.png", _("Health:")) ..
      -- TRANSLATORS: the current stats are: 13000 health, 2800 health gain.
      p(_([[The total life of a soldier. A Barbarian soldier starts with %1% health, and he will gain %2% health with each health level.]])):bformat(soldier.base_health, soldier.health_incr_per_level) ..
      h2_image("tribes/workers/barbarians/soldier/attack_level0.png", _("Attack:")) ..
      -- TRANSLATORS: the current stats are: 1400 damage, gains 850 damage points.
      p(_([[The amount of damage a soldier will inflict on the enemy when an attack is successful. A Barbarian soldier with attack level 0 inflicts ~%1% points of health damage when he succeeds in hitting an enemy. For each attack level, he gains %2% damage points.]])):bformat(soldier.base_min_attack + (soldier.base_max_attack - soldier.base_min_attack) / 2, soldier.attack_incr_per_level) ..
      -- The Atlanteans' image, because the Barbarian one has a white background
      h2_image("tribes/workers/atlanteans/soldier/defense_level0.png", _("Defense:")) ..
      -- TRANSLATORS: the current stats are: 3%. The calculated health value is 3395
      -- TRANSLATORS: The last two %% after the placeholder are the percent symbol.
      p(_([[The defense is the percentage that is subtracted from the attack value. The Barbarians cannot train in this skill and therefore have always defense level 0, which means that the damage is always reduced by %1%%%. If an attacker with an attack value of 3500 points hits a Barbarian soldier, the Barbarian will lose 3500×%2%%% = %3% health.]])):bformat(soldier.base_defense, (100 - soldier.base_defense), 3500 * (100 - soldier.base_defense) / 100) ..
      h2_image("tribes/workers/barbarians/soldier/evade_level0.png", _("Evade:")) ..
      -- TRANSLATORS: the current stats are: 25% evade, increases in steps of 15%.
      -- TRANSLATORS: The last two %% after the placeholder are the percent symbol.
      p(_([[Evade is the chance that the soldier is able to dodge an attack. A level 0 Barbarian has a %1%%% chance to evade an attack, and this increases in steps of %2%%% for each level.]])):bformat(soldier.base_evade, soldier.evade_incr_per_level)
   ),
   w = messagebox_w_step(3),
   h = messagebox_h_step(5)
}

battlearena1 = {
   position = "topright",
   title = _("The Battle Arena"),
   body = (
      p(_([[Now I have talked about training and levels. Let me elaborate on that.]])) ..
      p(_([[A newly created soldier has no experience and is not very good at fighting. To make him stronger, you can build training sites.]])) ..
      p(_([[One of these training sites is the battle arena. It is a big and expensive building, and it trains soldiers in evade. Since soldiers get very hungry during their workout, this building needs a lot of food and strong beer. In a real game, you should have a good infrastructure before you build it.]])) ..
      li(_([[To see evade training in action, build a battle arena.]])) ..
      p(_([[While we’re waiting for the battle arena, you’ll probably notice some soldiers walking around. They are automatically exchanged from time to time. I’ll teach you about that later.]]))
   ),
   h = messagebox_h_step(1)
}

obj_battlearena = {
   name = "build_battlearena",
   title = _("Battle Arena"),
   number = 1,
   body = objective_text(_("Build a battle arena"),
      li(_([[Build a battle arena. It is a big building.]])) ..
      li_arrow(_([[Since the construction will take some time, you can change the game speed using %1$s and %2$s.]]):bformat(wl.ui.get_shortcut("game_speed_up"), wl.ui.get_shortcut("game_speed_down")))
   )
}

battlearena2 = {
   position = "topright",
   title = _("The Battle Arena"),
   body =
      h1(_("The Battle Arena Has Been Constructed")) ..
      p(_([[Very good. Our battle arena has been finished, and the soldiers are already walking towards it.]])) ..
      -- Not perfectly correct (some training steps need either bread or meat), but we do not want to confuse new players
      p(_([[The needed wares are also delivered there. For successful training, you need pitta bread and strong beer, as well as either fish or meat.]]) .. " " ..
      _([[For more information, you can have a look at the building’s help window, accessible via the question mark in every building’s window.]])) ..
      p(_([[To learn how far your soldiers have progressed in their training, you can have a look at their icons. They are modified by red dots:]])) ..
      li_image("tribes/workers/barbarians/soldier/evade_level0.png", _([[No red dots means that the soldier is not trained, so he has level 0. All your new recruits have this.]])) ..
      li_image("tribes/workers/barbarians/soldier/evade_level1.png", _([[With every successful training step, your soldier becomes stronger. This is indicated by a red dot. This soldier is on level 1 in evade training.]])) ..
      li_image("tribes/workers/barbarians/soldier/evade_level2.png", _([[When your soldier has reached the highest possible level (in this case level 2), this is indicated by a white background color.]])),
   h = messagebox_h_step(1)
}

trainingcamp1 = {
   position = "topright",
   title = _("The Training Camp"),
   body = (
      h1(_("The Training Camp")) ..
      p(_([[There is a second training site: the training camp. It is a big building too, and to complement the battle arena, it trains attack and health (remember, the Barbarian soldiers cannot be trained in defense).]])) ..
      li(_([[Build a training camp.]]))
   )
}

obj_trainingcamp = {
   name = "build_trainingcamp",
   title = _("Training Camp"),
   number = 1,
   body = objective_text(_("Build a training camp"),
      p(_([[The battle arena only trains the soldiers in evade. To get the strongest possible soldier, you also need to build a training camp, which trains them in attack and health.]])) ..
      li(_([[Build a training camp.]]))
   )
}

trainingcamp2 = {
   position = "topright",
   title = _("The Training Camp"),
   body = (
      p(_([[Great, our training camp has now been finished, too. Now nothing will hinder us from getting the strongest warriors the world has ever seen.]])) ..
      p(_([[To train in the training camp, our soldiers need food like in the battle arena, but no strong beer. Instead, they need different axes for attack training and helmets for health training.]])) ..
      p(_([[This equipment is produced in smithies out of coal, iron, and sometimes gold. You will learn more about this in the second scenario of the Barbarian campaign.]])) ..
      p(_([[You should also keep in mind that each of the tribes in Widelands has its own way of training, so the buildings and wares are different. Also, the ability levels cannot be compared: an Imperial soldier has a base attack of %1% at level 0, while a Barbarian soldier at the same level only has a base attack of %2%.]]):bformat(empire_soldier.base_min_attack, soldier.base_min_attack))
   ),
   h = messagebox_h_step(-1)
}

scouting1 = {
   position = "topright",
   title = _("Scout’s Hut"),
   body = (
      h1(_("Explore Your Surroundings")) ..
      p(_([[Large parts of the map haven’t been explored yet. It might be a good idea to know which direction is best for expanding our empire.]])) ..
      p(_([[You can try your luck and expand randomly, but this is risky. A safer way is to use a scout to explore unseen parts of the map. What if he finds mountains overflowing with gold?]])) ..
      p(_([[We will need a scout’s hut to start exploring. It is a small building.]])) ..
      li_object("barbarians_scouts_hut", _([[Build a scout’s hut.]]), plr.color)
   ),
   h = messagebox_h_step(3)
}

obj_scouting1 = {
   name = "build_scouts_hut",
   title = _("Scout’s Hut"),
   number = 1,
   body = objective_text(_("Build a scout’s hut"),
      p(_([[It’s good to know your surroundings. A scout will explore unseen parts of the map for you.]])) ..
      li(_([[Build a Scout’s Hut.]]))
   ),
}

scouting2 = {
   position = "topright",
   title = _("Scout is ready"),
   body = (
      h1(_("Ready to go!")) ..
      p(_([[Well done! Your scout’s hut has been built. While our scout is moving in, let’s learn a little bit more about him.]])) ..
      p(_([[First of all, he will need to take some food with him on his scouting trips. Fortunately, we have some rations in our warehouse.]])) ..
      li_object("barbarians_scout", _([[When provided with food, he will walk randomly around the area. You should follow his movement before fog of war hides what he saw.]]), plr.color)
   )
}

obj_scouting2 = {
   name = "explore_map",
   title = _("Scout"),
   number = 1,
   body = objective_text(_("Explore the map"),
      p(_([[Wait for the scout to explore unseen areas.]])) ..
      li(_([[Observe your scout.]]))
   )
}

scouting3 = {
   position = "topright",
   title = _("Scout made progress"),
   body = (
      h1(_("New horizons?")) ..
      p(_([[As you can see, scouts can go quite far. The good news is that there are no enemies around.]])) ..
      p(_([[You can use the minimap to see the exploration’s progress.]])) ..
      p(_([[Don’t forget that scouting is hard work and as such cannot be done without provision of food.]]))
   ),
   h = messagebox_h_step(-3)
}

heroes_rookies = {
   position = "topright",
   title = _("Heroes and Rookies"),
   body = (
      h1(_("Heroes and Rookies")) ..
      p(_([[While we wait for our soldiers to start their training, let me tell you what we can do with them.]])) ..
      p(_([[In every military building, you can set the preference for heroes (trained soldiers) or rookies. From time to time, a soldier will walk out of the building and be replaced by a stronger/weaker one automatically – this is what you saw earlier.]])) ..
      p(_([[The initial setting depends on the type of the building. For the Barbarians, the sentry is the only building that prefers rookies by default. You should change this setting to fit your current needs.]])) ..
      p(_([[When you are expanding into no man’s land, you can make your buildings prefer rookies. When you are planning to attack, send heroes into that region. Conquered buildings always prefer heroes.]]))
   )
}

soldier_capacity = {
   position = "topright",
   title = _("Soldier capacity"),
   body = (
      h1(_("Adjusting the number of soldiers")) ..
      p(_([[There is another way how you can control the strength of a military building: by the number of soldiers stationed there. Just click on the arrow buttons to decrease or increase the desired number of soldiers. Every building has a maximum capacity. In case of the barrier, it is five, for example.]])) ..
      p(_([[If you wish to send a certain soldier away, you can simply click on it. It will then be replaced by another soldier.]])) ..
      p(_([[Let me also describe what the numbers in the status string mean. This string can contain an arrow and up to three numbers, e.g. ‘↑ 1 (+5) soldier (+2)’.]])) ..
      li(_([[The arrow shows whether the building is set to prefer heroes (upwards arrow) or rookies (downwards arrow).]])) ..
      li(_([[The first number describes how many soldiers are currently in this building. In this example, only one soldier is left inside (each military building is always guarded by at least one soldier).]])) ..
      li(_([[The second number tells you how many additional soldiers reside in this building, but are currently outside. The five soldiers may be attacking an enemy. They will return when they have been successful.]])) ..
      li(_([[The third number indicates the missing soldiers. From the eight soldiers (1 + 5 + 2) you wish to have here, two may have died. They will be replaced by new soldiers from your warehouse, if possible.]]))
   ),
   h = messagebox_h_step(3)
}

preference_demo = {
   position = "topright",
   title = _("Send some heroes to the sentry"),
   body = (
      h1(_("Try it for yourself"))
   ),
   h = messagebox_h_step(-2),
   field = f_sentry_to_reinforce
}

obj_preference = {
   name = "heroes_to_sentry",
   title = _("Reinforcements"),
   number = 1,
   body = objective_text(_("Send heroes to the south-eastern sentry"),
      p(_([[Set the preference of the south-eastern sentry to heroes and watch as the replacements arrive.]])) ..
      p(_([[You can also use this opportunity to experiment with the heroes/rookies preference and the capacity in the other military buildings too.]]))
   )
}

hq_soldiers = {
   position = "topright",
   title = _("Soldiers in the headquarters"),
   body = (
      h1(_("Soldiers in the headquarters")) ..
      p(_([[Your headquarters has some capabilities of military sites too: It conquers some land, the enemy can attack it directly, and the stored soldiers defend it and its surroundings when attacked. On the other hand, there’s a difference too: you can’t start an attack with the soldiers in your headquarters.]])) ..
      p(_([[The military capabilities of the headquarters are a big difference from plain warehouses that don’t conquer land, and need nearby military sites for defense. Soldiers stored in plain warehouses don’t participate in any fighting, and plain warehouses can’t be attacked directly.]]))
   ),
   h = messagebox_h_step(-1),
   field = f_hq
}

hq_status = {
   position = "topright",
   title = _("Soldier settings of the headquarters"),
   body = (
      h1(_("Soldier settings of the headquarters")) ..
      p(_([[While all soldiers who happen to be in your headquarters help defending it, they are not permanently assigned to the headquarters, so they can be sent away any time when a military site needs a soldier. Fortunately you can also assign some soldiers to the defense of the headquarters the same way you set soldier capacity and preference for military sites. If you do so, the headquarters will only let surplus soldiers be sent to other buildings, but not soldiers from the assigned garrison.]])) ..
      p(_([[If you look at the status lines, you can see that your warehouse has nothing in it, but your headquarters has a ‘—’ sign initially. That means that there is no garrison set up to protect the headquarters, though there may still be some soldiers stored there. If you increase the desired number of soldiers to more than zero, then the headquarters will show the same soldier information as military sites in the status. Surplus soldiers are never shown in the status.]])) ..
      p(_([[You can see and change the soldier settings in the third (last) tab of the headquarters window. This tab also shows you the number of present soldiers of each possible training level combination.]]))
   ),
   h = messagebox_h_step(4)
}

obj_hq_garrison = {
   name = "hq_garrison",
   title = _("We need guards in our headquarters!"),
   number = 1,
   body = objective_text(_("Bring some soldiers to the headquarters"),
      p(_([[Set the soldier capacity of the headquarters to 5 and watch them arrive.]]))
   )
}

dismantle = {
   position = "topright",
   title = _("Dismantle your sentry"),
   body = (
      h1(_("Dismantling military buildings")) ..
      p(_([[In military buildings, you can only reduce the number of soldiers to one. The last soldier of a building will never come out (unless this building is attacked). If you want to have your soldier elsewhere, you will have to dismantle or burn down the building.]])) ..
      p(_([[However, destroying a military building is always linked with a risk: the land is still yours, but it is no longer protected. Any enemy that builds his own military sites can take over that land without a fight, causing your buildings to burst into flames. Furthermore, some parts of the land can now be hidden under the fog of war. You should therefore only dismantle military buildings deep inside your territory where you are safe from enemies.]])) ..
      p(_([[Have you seen your sentry? Since it cannot contain many soldiers and is next to a stronger barrier, it is rather useless.]])) ..
      -- TRANSLATORS: 'it' refers to the Barbarian sentry
      li(_([[Dismantle it.]]))
   ),
   w = messagebox_w_step(2),
   h = messagebox_h_step(4),
   field = f_sentry_to_dismantle
}

obj_dismantle = {
   name = "dismantle_sentry",
   title = _("Soldiers, dismissed!"),
   number = 1,
   body = objective_text(_("Dismantle your north-western sentry"),
      p(_([[You can control the number of soldiers stationed at a military site with the arrow buttons. If you want to get even your last soldier out, you will have to destroy it. However, it then will no longer protect your territory, which will make it vulnerable to hostile attacks.]])) ..
      li(_([[Dismantle your sentry in the north-west, next to the barrier.]]))
   )
}

dismantle_done = {
   position = "topright",
   title = _("Soldiers dismissed"),
   body = p(_([[Well done. Now you know how to draw back your soldiers from the places where you don’t need them.]])),
   w = messagebox_w_step(-1),
   h = messagebox_h_step(-4),
}

fortress_enhancement = {
   position = "topright",
   title = _("Enhance Your Fortress"),
   body = (
      h1(_("Enhancing Buildings")) ..
      p(_([[Now that you have started training your soldiers, it is time to tell you how to reinforce your front line.]])) ..
      p(_([[Your fortress is already quite strong and conquers a lot of space. But there is an even bigger building: the citadel.]])) ..
      p(_([[Citadels can’t be built directly. Instead, you’ll have to construct a fortress first and then enhance it to a citadel. To do so, click on the fortress, then choose the ‘Enhance to Citadel’ button.]])) ..
      p(_([[Your soldiers will leave the fortress while the construction is going on. This means that your fortress will lose its military influence, as I described above.]])) ..
      li(_([[Enhance your fortress to a citadel now.]]))
   ),
   h = messagebox_h_step(4),
   field = citadel_field
}

obj_fortress = {
   name = "enhance_fortress",
   title = _("Enhance Your Fortress"),
   number = 1,
   body = objective_text(_("Enhance your fortress to a citadel"),
      li(_([[Enhance your fortress to a mighty citadel.]])) ..
      li_arrow(_([[The citadel can house 12 soldiers, and it is the biggest military building the Barbarians can build. It also costs a lot of resources and takes a long time to build. It is most suited to guard strategically important points like constricted points or mountains.]]))
   )
}

training_preference_intro = {
   position = "topright",
   title = _("Training preferences: Introduction"),
   body = (
      h1(_("Training site preferences")) ..
      p(_("While the citadel is getting built, let me tell you about the soldier preference setting of trainingsites.")) ..
      p(_("Just like in military buildings, you can control the soldiers in the training sites too, but the soldier settings are in the third (last) tab of the training site windows. The preference works a little differently though: When there are empty positions, stronger or weaker soldiers will fill them according to the preference, just like in military buildings, but training sites will not replace soldiers automatically as long as they can be trained. Soldiers will be sent away either when they have reached the maximum levels the site can train, or when the site has not had the required wares to train any of the present soldiers for a while, but it has wares to train some other soldiers who are in a warehouse. You can also send soldiers away by clicking on them.")) ..
      p(_("The other difference is that the soldier preference controls the training sequence too: If set to heroes or rookies, then the strongest or weakest soldier, who has all required wares present in the building for his next level, will be trained next. If no preference is selected, then each training level will be tried in turn, and the first soldier who needs it will be trained, regardless of his relative strength."))
   ),
   h = messagebox_h_step(1)
}

watch_training = {
   position = "topright",
   title = _("Training preferences: Watch the effect"),
   body = (
      h1(_("A little demonstration")) ..
      p(_("Let me show you what this means.")) ..
      p(_("First of all, please open the windows of both the battle arena and the training camp, and select the soldiers tab in both. The preference should be heroes in both if you haven’t changed it earlier. If you did, please set it back to heroes.")) ..
      p(_("It may be easier to see the changes in the Soldier Statistics window. You can open it by pressing %s."):bformat(wl.ui.get_shortcut("game_stats_soldiers"))) ..
      p(_("Also, please set the number of soldiers to four in both. That will be enough to see the difference between the preference settings, but few enough to finish their training in the time we have.")) ..
      p(_("Each training step needs more than half a minute, so you may want to increase the game speed too."))
   ),
   w = messagebox_w_step(3),
   h = messagebox_h_step(5)
}

obj_watch_training = {
   name = "watch_training",
   title = _("Watch the training"),
   number = 1,
   body = objective_text(_("Watch your soldiers getting trained"),
      li(_("Open the windows of both the battle arena and the training camp, and select the soldiers tab in both.")) ..
      li(_("Set the number of soldiers to four in both.")) ..
      li(_("Increase the game speed.")) ..
      li(_("Open the Soldier Statistics window.")) ..
      li(_("Sit back and watch the little red dots accumulate and fully trained soldiers get replaced.")) ..
      li(_("Try to guess which soldier will be the next.")) ..
      li(_("You can also experiment with sending some soldiers away to see who they will be replaced with.")) ..
      li(_("Whenever there are three soldiers of the same strength, send one or two of them away to have a good mix. Otherwise it will be harder to see the effect of the different preferences."))
   )
}

train_heroes = {
   position = "topright",
   title = _("Training preferences: Heroes"),
   body = (
      h1(_("Strongest first")) ..
      p(_("The simplest case is the default: always train the strongest soldier. If the site has all wares and you start with all rookies, then a single soldier will go through all training steps. All others will wait patiently until he reaches the highest level of the site and leaves.")) ..
      p(_("In this tutorial, we started with some soldiers with partial training. You will see that the training of the strongest will always be finished first, then the next strongest and so on."))
   ),
   h = messagebox_h_step(1)
}

obj_train_heroes = {
   name = "train_heroes",
   title = _("Training the strongest soldiers"),
   number = 1,
   body = objective_text(_("Watch the strongest soldiers getting trained first"),
      li(_("Make sure the soldier preference is heroes in both the battle arena and the training camp."))
   )
}

train_rookies = {
   position = "topright",
   title = _("Training preferences: Rookies"),
   body = (
      h1(_("It’s time for a change")) ..
      p(_("OK, that will be enough of the heroes setting. Now let’s see rookies.")) ..
      p(_("Always training the weakest soldier will bring all soldiers in the building up to the same level. There’s a catch though: When the first soldier becomes a hero, he will leave and a new rookie will come. When he arrives, he will get all the training, and all the others who only need the final step keep waiting. This is not a very good use of all the costly equipment they needed for their training.")) ..
      p(_("In real games, you will seldom have this good supply of wares, so you will usually have a more mixed selection of soldiers, but even then, with the rookies preference, you should regularly check your training sites and manage soldier replacement manually."))
   ),
   h = messagebox_h_step(2)
}

obj_train_rookies = {
   name = "train_rookies",
   title = _("Training the weakest soldiers"),
   number = 1,
   body = objective_text(_("Watch the weakest soldiers getting trained first"),
      p(_("Set the soldier preference of both the battle arena and the training camp to rookies."))
   )
}

train_any = {
   position = "topright",
   title = _("Training preferences: No preference"),
   body = (
      h1(_("... and the last one")) ..
      p(_("Just a little more patience, please. Now we can switch to no preference.")) ..
      p(_("As I said before, this setting tries each possible training step in turn. With a good supply, this will also usually train the same soldier through all levels, though it may switch soldiers any time when there are multiple candidates for the next training step. So if you start with all rookies, you won’t be able to tell the difference from the heroes setting.")) ..
      p(_("Your soldiers are likely at similar levels at the trainingsites now, as the result of the rookies setting. If so, I suggest you send away one of them before changing the setting to get replaced by a rookie, then another after changing it to be replaced by some random soldier. This way you will have soldiers of different levels available for a better demonstration of this setting. Then, when a soldier finishes his training, any other soldier may get picked who is at level 0 of the first training category of the site."))
   ),
   h = messagebox_h_step(3)
}

obj_train_any = {
   name = "train_any",
   title = _("Training with no preference"),
   number = 1,
   body = objective_text(_("Watch training with no preference"),
      li(_("Set the soldier preference of both the battle arena and the training camp to “No preference”.")) ..
      li(_("Try to make sure that there is a varied mix of soldiers at both sites."))
   )
}

function remind_training(missing)
   local reminder_def = {
      position = "center",
      title = _("Please watch the training sequence!"),
      w = messagebox_w_step(-1),
      h = messagebox_h_step(-3)
   }

   local body = ""

   if missing.windows then
      body = body .. li(_("Please keep both training site windows open at the soldiers tabs!"))
   end
   if missing.capacities then
      body = body .. li(_("Please set both training site capacities to four! Otherwise you won’t be able to see the differences."))
   end
   if missing.preferences then
      local set_pref = ""
      if missing.preferences == "heroes" then
         set_pref = _("Please set both training site preferences to heroes!")
      elseif missing.preferences == "rookies" then
         set_pref = _("Please set both training site preferences to rookies!")
      elseif missing.preferences == "any" then
         set_pref = _("Please set both training site preferences to no preference!")
      end
      body = body .. li(set_pref)
   end

   reminder_def.body = body

   return reminder_def
end

end_watching = {
   position = "topright",
   title = _("End of demonstration"),
   body = p(_("Thank you for your patience. You may close the training site windows now. I hope I helped you better understand the effect of the different training preference options.")),
   w = messagebox_w_step(-1),
   h = messagebox_h_step(-4)
}

attack_enemy = {
   position = "topright",
   field = wl.Game().map:get_field(29,4), -- show the lost territory
   title = _("Defeat your Enemy"),
   body = (
      h1(_("Defeat the Enemy")) ..
      p(_([[Great work, the citadel is finished. But what’s that? A hostile tribe has settled next to us while the citadel was under construction! Do you see how they took away a part of our land? And our lumberjack has now lost his place of work. This is what I was talking about. Let’s take our land back and defeat the enemy!]])) ..
      p(_([[To attack a building, click on its doors, choose the number of soldiers that you wish to send and click on the ‘Attack’ button.]]) .. " " .. _([[Your soldiers will come from all nearby military buildings. Likewise, the defenders will come from all nearby military buildings of the enemy and intercept your forces.]])) ..
      li(_([[Attack and conquer all military buildings of the enemy and destroy their headquarters.]]))
   ),
   h = messagebox_h_step(3)
}

obj_attack = {
   name = "defeat_the_enemy",
   title = _("Defeat Your Enemy"),
   number = 1,
   body = objective_text(_("Defeat the enemy tribe"),
      li(_([[Defeat the nearby enemy.]])) ..
      li_arrow(_([[To attack a building, click on its doors, choose the number of soldiers that you wish to send and click on the ‘Attack’ button.]]))
   )
}

conclude_tutorial = {
   title = _("Conclusion"),
   body = (
      h1(_("Conclusion")) ..
      p(_([[Thank you for playing this tutorial. I hope you enjoyed it and you learned how to create and train soldiers, how to control where they go and how to defeat an enemy. Did you see how easily you could overwhelm your enemy? Having trained soldiers is a huge advantage.]])) ..
      p(_([[But a war is expensive, and not always the path leading to the goal. When setting up a new game, you can also choose peaceful win conditions. You should definitely try them out, they’re worth it.]])) ..
      p(_([[You are now ready to play the campaigns. They will teach you about the different economies of the tribes. You can also play the remaining tutorials, but they are not crucial for succeeding in the campaigns.]]))
   ),
   allow_next_scenario = true,
}
