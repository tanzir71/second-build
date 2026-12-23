// Ad Stop: the short list. It is in the program, so it works from the first second, with no download.
// These are names of large advertising and tracking services, written down by us. A name here is stopped
// together with every name under it, and that includes the company's own website.
// The big list comes from the internet and is much longer. To let one of these names through, put it on
// your list of allowed names on the page.
#pragma once

namespace adstop {

static const char SHORT_LIST[] =
    // Google's advertising and counting
    "doubleclick.net\ngooglesyndication.com\ngoogleadservices.com\ngoogle-analytics.com\ngoogletagservices.com\n"
    "googletagmanager.com\nadservice.google.com\napp-measurement.com\n2mdn.net\n"
    // Meta, Amazon, Microsoft, X, LinkedIn, Pinterest, Snap, Yahoo, TikTok, Yandex: only their ad and counting names
    "an.facebook.com\npixel.facebook.com\namazon-adsystem.com\nbat.bing.com\nclarity.ms\nadnxs.com\nads-twitter.com\n"
    "px.ads.linkedin.com\nct.pinterest.com\ntr.snapchat.com\nads.yahoo.com\nanalytics.yahoo.com\nanalytics.tiktok.com\n"
    "an.yandex.ru\nmc.yandex.ru\nadfox.ru\n"
    // the markets where advertising space is sold
    "adsrvr.org\ncriteo.com\ncriteo.net\ntaboola.com\noutbrain.com\nrubiconproject.com\npubmatic.com\nopenx.net\n"
    "casalemedia.com\nindexww.com\nadvertising.com\nadform.net\nsmartadserver.com\nzedo.com\nbidswitch.net\nmathtag.com\n"
    "turn.com\ncontextweb.com\nsharethrough.com\nteads.tv\n3lift.com\nlijit.com\ngumgum.com\nmedia.net\nrevcontent.com\n"
    "mgid.com\nyieldmo.com\nadroll.com\nserving-sys.com\nspotxchange.com\n33across.com\nsonobi.com\nsimpli.fi\nbidr.io\n"
    "1rx.io\nemxdgt.com\ndotomi.com\nyieldlab.net\nstickyadstv.com\nzemanta.com\nconnatix.com\nadsymptotic.com\n"
    // counting who saw what
    "moatads.com\nscorecardresearch.com\nquantserve.com\nquantcount.com\nbluekai.com\ndemdex.net\nomtrdc.net\n2o7.net\n"
    "everesttech.net\nkrxd.net\nexelator.com\nrlcdn.com\nagkn.com\ntapad.com\ncrwdcntrl.net\ndoubleverify.com\n"
    "adsafeprotected.com\neyeota.net\nbttrack.com\npippio.com\nliadm.com\nmxpnl.com\nsegment.io\nnr-data.net\n"
    "c.statcounter.com\nhistats.com\naddthis.com\n"
    // advertising inside phone apps and games
    "applovin.com\nunityads.unity3d.com\nchartboost.com\nvungle.com\ninmobi.com\nadcolony.com\nmopub.com\n"
    "supersonicads.com\nstartappservice.com\nsmaato.net\nflurry.com\ntapjoy.com\ntapjoyads.com\nfyber.com\n"
    "inner-active.mobi\nmintegral.com\nrayjump.com\nappnext.com\nkochava.com\n"
    // pop-ups and pages that open by themselves
    "propellerads.com\npopads.net\npopcash.net\nadsterra.com\nexoclick.com\njuicyads.com\ntrafficjunky.net\n"
    "onclickads.net\nclickadu.com\nhilltopads.net\nadcash.com\nbidvertiser.com\ninfolinks.com\nrevenuehits.com\n"
    // televisions and phones that report home
    "samsungads.com\nsamsungacr.com\nlgsmartad.com\nad.xiaomi.com\nad.intl.xiaomi.com\ntracking.miui.com\n"
    "data.mistat.xiaomi.com\ndata.mistat.intl.xiaomi.com\nads.oppomobile.com\nadsfs.oppomobile.com";

}  // namespace adstop
