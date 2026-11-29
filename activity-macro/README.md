Open TikTok’s Activity / Mentions page, then open **RP Settings**. Save your signed-in username, sound rules and optional note. Set the limit to **1** for the first run, then tap **Start reposting from Mentions**. The settings sheet closes automatically.

The macro locates the notification list from its visible rows. It opens a mention, verifies the linked video, opens Share, and invokes TikTok’s Repost button. It returns to the Activity list between videos. The scanner starts from the current list position. It uses TikTok’s matching repost state to skip previously reposted videos or add a requested note when the existing repost has none.

Open **RP Settings** to stop or check status. The macro runs with TikTok in the foreground. A repost is recorded as confirmed only after checking TikTok’s refreshed state.

The iOS build, library imports, and IPA archive are verified in CI. The live iPhone navigation and repost action still need a device test. The scanner recognises TikTok’s Mentions group and notification metadata, plus English and Chinese mention labels. The final status reports how many rows it inspected and the list and row class it found.
