predicate gecode_neural_net(
  array[int] of var float: inputs, array[int] of int: input_id,
  array[int] of var float: outputs, array[int] of int: output_id,
  array[int] of float: bias, array[int] of float: edge_weight,
  array[int] of int: edge_parent, array[int] of int: first_edge,
  int: node_offset, int: edge_offset, int: neuron_type);

predicate fzn_neural_net(
  array[int] of var float: inputs, array[int] of int: input_id,
  array[int] of var float: outputs, array[int] of int: output_id,
  array[int] of float: bias, array[int] of float: edge_weight,
  array[int] of int: edge_parent, array[int] of int: first_edge,
  NEURON_TYPE: neuron_type) =
  if forall (i in index_set(inputs)) (
    has_bounds(inputs[i]) /\ lb(inputs[i]) != -infinity /\ ub(inputs[i]) != infinity
  ) then
    gecode_neural_net(inputs,input_id,outputs,output_id,bias,edge_weight,
      edge_parent,first_edge,min(index_set(bias)),min(index_set(edge_weight)),
      enum2int(neuron_type))
  else
    % The native network needs bounded inputs; decompose as the standard
    % library does.
    let {
      set of int: NODE = index_set(bias);
      set of int: EDGE = index_set(edge_weight);
      array[NODE] of var float: neuron;
    } in
    forall (i in index_set(inputs)) (neuron[input_id[i]] = inputs[i]) /\
    forall (i in index_set(outputs)) (neuron[output_id[i]] = outputs[i]) /\
    forall (i in NODE diff array2set(input_id)) (
      let {
        int: last = if i = max(NODE) then max(EDGE) else first_edge[i + 1] - 1 endif;
        var float: affine =
          sum (j in first_edge[i]..last) (edge_weight[j] * neuron[edge_parent[j]]) + bias[i];
      } in
      neuron[i] =
        if neuron_type = NT_RELU then
          max(0.0, affine)
        elseif neuron_type = NT_STEP then
          affine >= 0.0
        elseif neuron_type = NT_LINEAR then
          affine
        else
          ln(1.0 + exp(affine))
        endif
    )
  endif;
