-- This file defines the font sets available for different languages.
--
-- Define which fontset you wish to use for your language in locales.lua.
--
-- When adding a new fontset, also make sure you have all pertinent license
-- and source information collected in its folder.


return {
   -- This is the default set and always needs to be complete. It covers all possible font styles.
   default = {
      -- If your language doesn't distinguish between serif and sans serif fonts, please use the sans set.
      -- Your font set should always define "sans".
      sans = "DejaVu/DejaVuSans.ttf",
      sans_bold = "DejaVu/DejaVuSans-Bold.ttf",
      sans_italic = "DejaVu/DejaVuSans-Oblique.ttf",
      sans_bold_italic = "DejaVu/DejaVuSans-BoldOblique.ttf",
      -- If your font set doesn't have serif or condensed variants, sans will be used instead.
      serif = "DejaVu/DejaVuSerif.ttf",
      -- Add bold and italic variants if your font set has them.
      serif_bold = "DejaVu/DejaVuSerif-Bold.ttf",
      serif_italic = "DejaVu/DejaVuSerif-Italic.ttf",
      serif_bold_italic = "DejaVu/DejaVuSerif-BoldItalic.ttf",
      condensed = "DejaVu/DejaVuSansCondensed.ttf",
      condensed_bold = "DejaVu/DejaVuSansCondensed-Bold.ttf",
      condensed_italic = "DejaVu/DejaVuSansCondensed-Oblique.ttf",
      condensed_bold_italic = "DejaVu/DejaVuSansCondensed-BoldOblique.ttf",
      -- If the direction isn't defined, your font set will default to "ltr" = left-to-right.
      -- For right-to-left or bidirectional (BiDi) languages, use "rtl".
      direction = "ltr",
      -- This is used to calculate line height for the fontset. Use any character for your language's script.
      representative_character = "a",
      size_offset = 0
   },

   arabic = {
      sans = "DejaVu/DejaVuSans.ttf",
      sans_bold = "DejaVu/DejaVuSans-Bold.ttf",
      sans_italic = "DejaVu/DejaVuSans-Oblique.ttf",
      sans_bold_italic = "DejaVu/DejaVuSans-BoldOblique.ttf",
      condensed = "DejaVu/DejaVuSansCondensed.ttf",
      condensed_bold = "DejaVu/DejaVuSansCondensed-Bold.ttf",
      condensed_italic = "DejaVu/DejaVuSansCondensed-Oblique.ttf",
      condensed_bold_italic = "DejaVu/DejaVuSansCondensed-BoldOblique.ttf",
      -- DejaVu serif doesn't have the Arabic glyphs
      -- this one's a calligraphic Arabic font
      serif = "amiri/amiri-regular.ttf",
      serif_bold = "amiri/amiri-bold.ttf",
      serif_italic = "amiri/amiri-slanted.ttf",
      serif_bold_italic = "amiri/amiri-boldslanted.ttf",
      direction = "rtl",
      representative_character = "ا",
      size_offset = 0
   },

   cjk = {
      sans = "MicroHei/wqy-microhei.ttc",
      representative_character = "简",
   },

   devanagari = {
      sans = "Nakula/nakula_cleaned.ttf",
      representative_character = "ह",
      direction = "rtl",
      size_offset = 2
   },

   hebrew = {
      sans = "DejaVu/DejaVuSans.ttf",
      sans_bold = "DejaVu/DejaVuSans-Bold.ttf",
      sans_italic = "DejaVu/DejaVuSans-Oblique.ttf",
      sans_bold_italic = "DejaVu/DejaVuSans-BoldOblique.ttf",
      condensed = "DejaVu/DejaVuSansCondensed.ttf",
      condensed_bold = "DejaVu/DejaVuSansCondensed-Bold.ttf",
      condensed_italic = "DejaVu/DejaVuSansCondensed-Oblique.ttf",
      condensed_bold_italic = "DejaVu/DejaVuSansCondensed-BoldOblique.ttf",
      -- DejaVu serif doesn't have the Hebrew glyphs
      -- this one's a calligraphic Hebrew font
      serif = "Culmus/FrankRuehlCLM-Medium.otf",
      serif_bold = "Culmus/FrankRuehlCLM-Bold.otf",
      serif_italic = "Culmus/FrankRuehlCLM-MediumOblique.otf",
      representative_character = "א",
      direction = "rtl",
      size_offset = 0
   }
}
