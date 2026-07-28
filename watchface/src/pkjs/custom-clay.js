/**
 * Custom behaviour for the configuration page.
 *
 * This function runs inside the config page rather than in PebbleKit JS: Clay
 * serializes it and evaluates it in the browser. It can therefore not require
 * anything and cannot reach any variable declared outside it — everything it
 * needs must be written within its body.
 *
 * Its only job is to give the donate button a destination. Assigning to
 * window.location.href hands the link to the browser; an embedded donate
 * widget would instead open inside the config page's web view, which is barely
 * a hundred pixels wide and offers no way back.
 */
module.exports = function() {
  var Clay = this;

  Clay.on(Clay.EVENTS.AFTER_BUILD, function() {
    var button = Clay.getItemById('donate_button');
    if (!button) {
      return;
    }
    button.on('click', function() {
      window.location.href = 'https://ko-fi.com/pagnotta34838';
    });
  });
};
