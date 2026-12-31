// No tabs, URLs or history. Only send fixture values on an explicit click.
chrome.action.onClicked.addListener(async () => {
  const before = {Session:"fixture", Tab:1, Window:2, Generation:1,
    ConfirmedNormal:true, Connected:true, Focused:true, Allowed:true};
  let text = "ERR";
  try {
    for (const change of [{}, {ConfirmedNormal:false}, {Tab:2}, {Generation:3}, {Connected:false}]) {
      const reply = await chrome.runtime.sendNativeMessage("dev.timelens.m0",
        {before, after:{...before, ...change}});
      if (reply.match !== (Object.keys(change).length === 0)) throw Error("mismatch");
    }
    text = "OK";
  } finally {
    await chrome.action.setBadgeText({text});
  }
});
