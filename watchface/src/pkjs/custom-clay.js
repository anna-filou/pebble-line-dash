/**
 * Runs inside the config page, not in PebbleKit JS: Clay serializes this
 * function and evaluates it in the browser. It therefore cannot require
 * anything or reach any variable defined out here — everything it needs has to
 * be written inside it.
 *
 * All it does is give the donate button somewhere to go. Setting
 * window.location.href hands the link to the browser, which is what a link
 * should do; an embedded donate widget would open inside the config page's web
 * view, a hundred pixels wide and with no way back.
 *
 * Ko-fi rather than GitHub Sponsors: sponsoring on GitHub takes an account
 * with a verified address and a card on file before the first cent moves,
 * while Ko-fi takes a card or PayPal from a guest. The fee is the same — both
 * keep 0 % of a donation.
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
